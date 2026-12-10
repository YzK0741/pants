#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>

import iomanager;
import net.address;
import net.connection;
import net.endpoint;
import net.tcp_server;

namespace {

std::atomic<bool> stop_requested{false};

void handle_signal(int) {
  stop_requested.store(true);
}

std::string make_response() {
  const std::string body =
      "<!doctype html>\n"
      "<html lang=\"zh-CN\">\n"
      "<head><meta charset=\"utf-8\"><title>pants</title></head>\n"
      "<body><h1>Hello from pants</h1><p>这是一个固定响应。</p></body>\n"
      "</html>\n";
  std::string response;
  response += "HTTP/1.1 200 OK\r\n";
  response += "Content-Type: text/html; charset=utf-8\r\n";
  response += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  response += "Connection: close\r\n";
  response += "\r\n";
  response += body;
  return response;
}

} // namespace

int main(int argc, char** argv) {
  const std::uint16_t port =
      argc > 1 ? static_cast<std::uint16_t>(std::atoi(argv[1])) : static_cast<std::uint16_t>(8080);

  const auto response = std::make_shared<const std::string>(make_response());

  auto server = pants::tcp_server::create(
      pants::endpoint{pants::address{pants::address_v4::any()}, port},
      [response](pants::connection::shared peer) {
        peer->set_message_handler(
            [response](const pants::connection::shared& self, std::span<const char>) {
              (void)self->send(std::string_view(*response));
              self->close();
            });
      });
  if (!server) {
    std::fputs("cannot create server\n", stderr);
    return 1;
  }

  std::signal(SIGINT, handle_signal);
  std::signal(SIGTERM, handle_signal);
  std::signal(SIGQUIT, handle_signal);

  pants::iomanager io(2, false, "http-hello");
  io.start();
  io.add_task([&server] {
    if (!server->start()) {
      std::fputs("cannot start server\n", stderr);
      stop_requested.store(true);
    }
  });

  std::printf("listening on http://127.0.0.1:%u/\n", static_cast<unsigned>(port));
  std::fflush(stdout);

  while (!stop_requested.load()) {
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
  }

  std::atomic<bool> finished{false};
  std::thread watchdog([&finished] {
    for (int attempt = 0; attempt < 40; ++attempt) {
      if (finished.load(std::memory_order_acquire)) {
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    std::fputs("shutdown timeout, forcing exit\n", stderr);
    std::fflush(stderr);
    std::_Exit(0);
  });
  watchdog.detach();

  server->stop();
  io.stop();
  finished.store(true, std::memory_order_release);
  return 0;
}
