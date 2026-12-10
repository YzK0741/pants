#include <netinet/in.h>
#include <sys/socket.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <memory>
#include <thread>

import net.address;
import net.endpoint;
import net.listener;
import net.socket;
import iomanager;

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
  using pants::listener;
  using pants::socket;

  const auto server = listener::create(endpoint{address{address_v4::loopback()}, 0});
  check(server != nullptr && server->is_valid(), "create listener");
  if (server == nullptr) {
    return 1;
  }

  const auto local = server->local_endpoint();
  check(local.has_value() && local->port() != 0, "listener local endpoint");
  if (!local) {
    return 1;
  }

  const auto duplicate = listener::create(*local);
  check(duplicate == nullptr, "duplicate listener on same port rejected");

  const auto client = socket::create_tcp();
  check(static_cast<bool>(client), "create client");
  if (!client) {
    return 1;
  }

  bool connected = false;
  std::thread connector([&connected, &client, &local] {
    connected = client->connect(*local, 0);
  });

  const auto accepted = server->accept();
  connector.join();

  check(connected, "client connect to listener");
  check(static_cast<bool>(accepted), "listener accept");
  if (!accepted) {
    return 1;
  }

  const char request[] = "hello";
  check(client->send(std::span<const char>(request, sizeof(request) - 1)) == 5, "client send");
  char buffer[8]{};
  check(accepted->recv(std::span<char>(buffer, sizeof(buffer))) == 5, "accepted recv");
  check(std::strcmp(buffer, "hello") == 0, "accepted payload");

  const char response[] = "ok";
  check(accepted->send(std::span<const char>(response, sizeof(response) - 1)) == 2, "accepted send");
  char back[8]{};
  check(client->recv(std::span<char>(back, sizeof(back))) == 2, "client recv");
  check(std::strcmp(back, "ok") == 0, "client payload");

  check(client->close(), "close client");
  check(accepted->close(), "close accepted");
  check(server->close(), "close listener");
  check(!server->is_valid(), "listener invalid after close");

  {
    std::atomic<int> started_accepted{0};
    std::atomic<bool> ready{false};
    std::atomic<std::uint16_t> started_port{0};
    pants::iomanager sched(1, false, "listener-start");
    sched.start();
    sched.add_task([&started_accepted, &ready, &started_port] {
      auto started_server = listener::create(endpoint{address{address_v4::loopback()}, 0});
      if (!started_server) {
        return;
      }
      const auto local_start = started_server->local_endpoint();
      if (!local_start) {
        return;
      }
      started_port.store(local_start->port());
      ready.store(true);
      started_server->start([&started_accepted, started_server](socket::shared client) {
        char buffer[8]{};
        (void)client->recv(buffer, sizeof(buffer));
        const int current = started_accepted.fetch_add(1) + 1;
        if (current >= 2) {
          started_server->stop();
        }
      });
    });

    for (int attempt = 0; attempt < 500 && !ready.load(); ++attempt) {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    check(ready.load() && started_port.load() != 0, "listener start ready");

    if (ready.load()) {
      for (int index = 0; index < 2; ++index) {
        const auto start_client = socket::create_tcp();
        check(static_cast<bool>(start_client), "start client create");
        if (!start_client) {
          break;
        }
        const bool connected_start =
            start_client->connect(endpoint{address{address_v4::loopback()}, started_port.load()}, 0);
        check(connected_start, "start client connect");
        const char payload[] = "x";
        (void)start_client->send(std::span<const char>(payload, 1));
        (void)start_client->close();
      }
      for (int attempt = 0; attempt < 500 && started_accepted.load() < 2; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      check(started_accepted.load() == 2, "listener start accepted twice");
    }
    sched.stop();
  }

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_listener ok");
  return 0;
}
