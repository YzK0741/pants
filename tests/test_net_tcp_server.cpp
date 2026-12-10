#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <thread>

import iomanager;
import net.address;
import net.connection;
import net.endpoint;
import net.socket;
import net.tcp_server;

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
  using pants::connection;
  using pants::endpoint;
  using pants::tcp_server;

  std::atomic<int> received{0};
  std::atomic<bool> ready{false};
  std::atomic<std::uint16_t> port{0};
  std::string collected;
  std::mutex collected_mutex;

  const auto server = tcp_server::create(endpoint{address{address_v4::loopback()}, 0},
                                         [&received, &collected, &collected_mutex](connection::shared peer) {
    peer->set_message_handler(
        [&received, &collected, &collected_mutex](const connection::shared& self, std::span<const char> data) {
          {
            std::lock_guard lock(collected_mutex);
            collected.append(data.data(), data.size());
          }
          ++received;
          (void)self->send(data);
        });
  });
  check(server != nullptr && server->running() == false, "create tcp server");
  if (!server) {
    return 1;
  }

  const auto local = server->local_endpoint();
  check(local.has_value() && local->port() != 0, "tcp server local endpoint");
  if (!local) {
    return 1;
  }
  port.store(local->port());

  pants::iomanager io(1, false, "tcp-server");
  io.start();
  io.add_task([&server, &ready] {
    ready.store(server->start());
  });

  for (int attempt = 0; attempt < 500 && !ready.load(); ++attempt) {
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  check(ready.load(), "tcp server started");

  if (ready.load()) {
    for (const char* payload : {"abc", "def"}) {
      const auto client = pants::socket::create_tcp();
      check(static_cast<bool>(client), "client create");
      if (!client) {
        break;
      }
      check(client->connect(endpoint{address{address_v4::loopback()}, port.load()}, 0), "client connect");
      const auto length = static_cast<std::size_t>(std::strlen(payload));
      check(client->send(std::span<const char>(payload, length)) == static_cast<ssize_t>(length), "client send");
      char echo[8]{};
      check(client->recv(std::span<char>(echo, length)) == static_cast<ssize_t>(length), "client recv echo");
      check(std::memcmp(echo, payload, length) == 0, "client echo payload");
      (void)client->close();
    }

    for (int attempt = 0; attempt < 500 && received.load() < 2; ++attempt) {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(received.load() == 2, "server received two messages");
    {
      std::lock_guard lock(collected_mutex);
      check(collected == "abcdef", "server collected payload");
    }
  }

  server->stop();
  check(!server->running(), "tcp server stopped");
  io.stop();

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_tcp_server ok");
  return 0;
}
