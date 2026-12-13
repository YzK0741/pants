#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstdint>
#include <cstdio>
#include <format>
#include <string>

import net.address;
import net.endpoint;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

pants::address_v4 make_v4(std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) {
  return pants::address_v4{pants::address_v4::bytes_type{a, b, c, d}};
}

} // namespace

int main() {
  using pants::address;
  using pants::address_v4;
  using pants::address_v6;
  using pants::endpoint;

  const endpoint any{};
  check(any.family() == AF_INET, "default endpoint family");
  check(any.port() == 0, "default endpoint port");
  check(any.addr() == address{address_v4::any()}, "default endpoint address");
  check(any.to_string() == "0.0.0.0:0", "default endpoint to_string");
  check(any.size() == sizeof(sockaddr_in), "default endpoint size");

  const endpoint v4{address{make_v4(1, 2, 3, 4)}, 8080};
  check(v4.family() == AF_INET, "v4 endpoint family");
  check(v4.port() == 8080, "v4 endpoint port");
  check(v4.to_string() == "1.2.3.4:8080", "v4 endpoint to_string");
  check(std::format("{}", v4) == "1.2.3.4:8080", "endpoint formatter");
  check(v4.data()->sa_family == AF_INET, "v4 endpoint data family");
  check(v4.size() == sizeof(sockaddr_in), "v4 endpoint size");

  endpoint mutable_v4 = v4;
  mutable_v4.set_port(9090);
  check(mutable_v4.port() == 9090, "endpoint set_port");
  check(mutable_v4.to_string() == "1.2.3.4:9090", "endpoint set_port to_string");

  const endpoint v6{address{address_v6::loopback()}, 443};
  check(v6.family() == AF_INET6, "v6 endpoint family");
  check(v6.port() == 443, "v6 endpoint port");
  check(v6.to_string() == "[::1]:443", "v6 endpoint to_string");
  check(std::format("{}", v6) == "[::1]:443", "endpoint v6 formatter");
  check(v6.size() == sizeof(sockaddr_in6), "v6 endpoint size");

  sockaddr_in raw_v4{};
  raw_v4.sin_family = AF_INET;
  raw_v4.sin_port = htons(5000);
  raw_v4.sin_addr.s_addr = htonl(0x0A000001U);
  const auto parsed_v4 = endpoint::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v4), sizeof(raw_v4));
  check(parsed_v4.has_value(), "from_sockaddr v4");
  if (parsed_v4) {
    check(parsed_v4->port() == 5000, "from_sockaddr v4 port");
    check(parsed_v4->to_string() == "10.0.0.1:5000", "from_sockaddr v4 to_string");
  }

  sockaddr_in6 raw_v6{};
  raw_v6.sin6_family = AF_INET6;
  raw_v6.sin6_port = htons(5001);
  raw_v6.sin6_addr.s6_addr[15] = 1;
  const auto parsed_v6 = endpoint::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v6), sizeof(raw_v6));
  check(parsed_v6.has_value(), "from_sockaddr v6");
  if (parsed_v6) {
    check(parsed_v6->port() == 5001, "from_sockaddr v6 port");
    check(parsed_v6->to_string() == "[::1]:5001", "from_sockaddr v6 to_string");
  }

  check(!endpoint::from_sockaddr(nullptr, 0).has_value(), "from_sockaddr null");
  check(!endpoint::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v4), 4).has_value(),
        "from_sockaddr truncated");

  check(endpoint{address{make_v4(1, 2, 3, 4)}, 80} == endpoint{address{make_v4(1, 2, 3, 4)}, 80},
        "endpoint equality");
  check(endpoint{address{make_v4(1, 2, 3, 4)}, 80} != endpoint{address{make_v4(1, 2, 3, 4)}, 81},
        "endpoint port inequality");
  check(endpoint{address{make_v4(1, 2, 3, 4)}, 80} < endpoint{address{make_v4(1, 2, 3, 4)}, 81},
        "endpoint port ordering");
  check(endpoint{address{make_v4(1, 2, 3, 4)}, 80} < endpoint{address{make_v4(1, 2, 3, 5)}, 1},
        "endpoint address ordering");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_endpoint ok");
  return 0;
}
