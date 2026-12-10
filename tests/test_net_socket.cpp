#include <sys/socket.h>

#include <cstdio>
#include <cstring>
#include <span>
#include <thread>

import net.address;
import net.endpoint;
import net.socket;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

} // namespace

int main() {
  using pants::address;
  using pants::address_v4;
  using pants::endpoint;
  using pants::socket;

  const auto server = socket::create_tcp();
  check(server && server->is_valid(), "create tcp socket");
  if (!server) {
    return 1;
  }

  const endpoint loopback{address{address_v4::loopback()}, 0};
  check(server->bind(loopback), "bind loopback");
  check(server->listen(4), "listen");

  const auto local = server->local_endpoint();
  check(local.has_value() && local->port() != 0, "local endpoint port assigned");
  const auto timeout_socket = socket::create_tcp();
  check(timeout_socket && timeout_socket->send_timeout() == 0 && timeout_socket->recv_timeout() == 0,
        "default timeouts");
  if (timeout_socket) {
    check(timeout_socket->set_send_timeout(1000), "set send timeout");
    check(timeout_socket->set_recv_timeout(2000), "set recv timeout");
    check(timeout_socket->send_timeout() == 1000, "send timeout stored");
    check(timeout_socket->recv_timeout() == 2000, "recv timeout stored");
    check(timeout_socket->close(), "close timeout socket");
  }

  int socket_type = 0;
  check(server->get_option(SOL_SOCKET, SO_TYPE, socket_type), "get SO_TYPE");
  check(socket_type == SOCK_STREAM, "SO_TYPE stream");

  check(!server->tls_enabled(), "tls disabled by default");
  check(server->tls_handle() == nullptr, "tls handle null");

  const auto client = socket::create_tcp();
  check(static_cast<bool>(client), "create client socket");
  if (!client) {
    return 1;
  }

  bool connected = false;
  std::thread connector([&connected, &client, &local] {
    connected = client->connect(*local, 0);
  });

  const auto accepted = server->accept();
  connector.join();

  check(connected, "client connect");
  check(accepted && accepted->is_valid(), "server accept");
  if (!accepted) {
    return 1;
  }

  const auto remote = accepted->remote_endpoint();
  check(remote.has_value() && remote->port() != 0, "accepted remote endpoint");

  const char request[] = "ping";
  check(accepted->send(std::span<const char>(request, sizeof(request) - 1)) == 4, "server send");
  char buffer[8]{};
  check(client->recv(std::span<char>(buffer, sizeof(buffer))) == 4, "client recv");
  check(std::strcmp(buffer, "ping") == 0, "client payload");

  const char response[] = "pong";
  check(client->send(std::span<const char>(response, sizeof(response) - 1)) == 4, "client send");
  char server_buffer[8]{};
  check(accepted->recv(std::span<char>(server_buffer, sizeof(server_buffer))) == 4, "server recv");
  check(std::strcmp(server_buffer, "pong") == 0, "server payload");

  check(accepted->shutdown(SHUT_RDWR), "shutdown accepted");
  check(client->close(), "close client");
  check(!client->is_valid(), "client closed");
  check(accepted->close(), "close accepted");
  check(server->close(), "close server");

  const auto udp = socket::create_udp();
  check(udp && udp->is_valid(), "create udp socket");
  if (udp) {
    check(udp->close(), "close udp");
  }

  const auto udp6 = socket::create_udp6();
  check(udp6 && udp6->is_valid(), "create udp6 socket");
  if (udp6) {
    check(udp6->close(), "close udp6");
  }

  check(static_cast<bool>(socket::create(AF_INET, socket::transport::stream)), "create via transport");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_socket ok");
  return 0;
}
