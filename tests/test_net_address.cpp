#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstdint>
#include <cstdio>
#include <format>
#include <string>
#include <unordered_set>
#include <vector>

import net.address;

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
  using pants::net_errc;

  check(address_v4::any().to_string() == "0.0.0.0", "v4 any to_string");
  check(address_v4::loopback().to_string() == "127.0.0.1", "v4 loopback to_string");
  check(address_v4::broadcast().to_string() == "255.255.255.255", "v4 broadcast to_string");
  check(address_v4{std::uint32_t{0xC0A8010AU}}.to_uint() == 0xC0A8010AU, "v4 uint roundtrip");
  check(address_v4{std::uint32_t{0xC0A8010AU}}.to_string() == "192.168.1.10", "v4 uint to_string");
  check(address_v4::loopback().is_loopback(), "v4 is_loopback");
  check(address_v4::any().is_unspecified(), "v4 is_unspecified");
  check(address_v4{std::uint32_t{224} << 24U}.is_multicast(), "v4 is_multicast");

  const auto parsed_v4 = pants::parse_address_v4("192.168.1.10");
  check(parsed_v4.has_value(), "parse valid v4");
  if (parsed_v4) {
    check(parsed_v4->to_string() == "192.168.1.10", "parse v4 to_string roundtrip");
    check(parsed_v4->to_uint() == 0xC0A8010AU, "parse v4 to_uint");
  }

  check(pants::parse_address_v4("").error() == net_errc::empty, "parse empty v4");
  check(pants::parse_address_v4("1.2.3").error() == net_errc::invalid_v4, "parse invalid v4");
  check(pants::parse_address_v4("::1").error() == net_errc::invalid_v4, "parse v6 as v4");

  const auto parsed_v6 = pants::parse_address_v6("fe80::1%3");
  check(parsed_v6.has_value(), "parse v6 with scope");
  if (parsed_v6) {
    check(parsed_v6->scope_id() == 3, "v6 scope id");
    check(parsed_v6->to_string() == "fe80::1%3", "v6 scope to_string");
  }

  check(address_v6::loopback().is_loopback(), "v6 loopback");
  check(address_v6::any().is_unspecified(), "v6 any");
  const auto loopback_v6 = pants::parse_address_v6("::1");
  check(loopback_v6.has_value() && loopback_v6->is_loopback(), "parse v6 loopback");
  check(pants::parse_address_v6("").error() == net_errc::empty, "parse empty v6");
  check(pants::parse_address_v6("::gg").error() == net_errc::invalid_v6, "parse invalid v6");
  check(pants::parse_address_v6("fe80::1%").error() == net_errc::invalid_scope, "parse empty scope");
  check(pants::parse_address_v6("fe80::1%x").error() == net_errc::invalid_scope, "parse invalid scope");

  const auto mapped = pants::parse_address_v6("::ffff:1.2.3.4");
  check(mapped.has_value(), "parse v4 mapped");
  if (mapped) {
    check(mapped->is_v4_mapped(), "v4 mapped detection");
    const auto four = mapped->v4_mapped();
    check(four.has_value() && four->to_string() == "1.2.3.4", "v4 mapped extraction");
  }

  const address plain{make_v4(1, 2, 3, 4)};
  check(plain.is_v4(), "address is_v4");
  check(!plain.is_v6(), "address is not v6");
  check(plain.to_string() == "1.2.3.4", "address v4 to_string");
  check(address{}.to_string() == "0.0.0.0", "default address is 0.0.0.0");

  if (mapped) {
    const address mapped_address{address_v6{mapped->to_bytes()}};
    check(mapped_address.as_v4_if_mapped().has_value(), "as_v4_if_mapped on mapped");
  }
  check(plain.as_v4_if_mapped().has_value(), "as_v4_if_mapped on plain v4");

  const auto parsed_plain = pants::parse_address("10.1.2.3");
  check(parsed_plain.has_value() && parsed_plain->is_v4(), "parse_address v4 dispatch");
  const auto parsed_six = pants::parse_address("::1");
  check(parsed_six.has_value() && parsed_six->is_v6(), "parse_address v6 dispatch");
  check(pants::parse_address("").error() == net_errc::empty, "parse_address empty");
  check(pants::parse_address("1.2.3").error() == net_errc::invalid_v4, "parse_address invalid");
  check(pants::parse_address("::zz").error() == net_errc::invalid_v6, "parse_address invalid v6");

  check(address{make_v4(1, 2, 3, 4)} < address{address_v6::loopback()}, "v4 sorts before v6");
  check(address{make_v4(1, 2, 3, 4)} < address{make_v4(1, 2, 3, 5)}, "v4 ordering");
  check(address{make_v4(1, 2, 3, 4)} == address{make_v4(1, 2, 3, 4)}, "address equality");

  pants::address_hash hasher;
  check(hasher(address{make_v4(1, 2, 3, 4)}) == hasher(address{make_v4(1, 2, 3, 4)}), "hash equality");
  check(hasher(address{make_v4(1, 2, 3, 4)}) != hasher(address{address_v6::loopback()}), "hash v4 vs v6");
  std::unordered_set<address, pants::address_hash> set;
  set.insert(address{make_v4(1, 2, 3, 4)});
  set.insert(address{make_v4(1, 2, 3, 5)});
  set.insert(address{address_v6::loopback()});
  check(set.size() == 3, "address usable as unordered key");

  char small[2]{};
  check(!address_v6::loopback().to_chars(small).has_value(), "v6 to_chars buffer too small");
  char roomy[64]{};
  const auto length = address_v6::loopback().to_chars(roomy);
  check(length.has_value() && *length == 3, "v6 to_chars length");

  check(std::format("{}", address{make_v4(10, 0, 0, 1)}) == "10.0.0.1", "address formatter");
  check(std::format("{}", make_v4(10, 0, 0, 1)) == "10.0.0.1", "address_v4 formatter");
  check(std::format("{}", address_v6::loopback()) == "::1", "address_v6 formatter");
  check(std::format("{:>12}", make_v4(1, 2, 3, 4)) == "     1.2.3.4", "address_v4 formatter width");

  {
    const auto numeric = pants::resolve_address("127.0.0.1", AF_INET);
    check(numeric.has_value() && numeric->size() == 1 && numeric->front() == address{address_v4::loopback()},
          "resolve numeric v4");

    const auto localhost = pants::resolve_address("localhost", AF_INET);
    check(localhost.has_value() && !localhost->empty()
              && localhost->front() == address{address_v4::loopback()},
          "resolve localhost v4");

    const auto v6 = pants::resolve_address("::1", AF_INET6);
    check(v6.has_value() && !v6->empty() && v6->front() == address{address_v6::loopback()},
          "resolve numeric v6");

    const auto one = pants::resolve_one("127.0.0.1", AF_INET);
    check(one.has_value() && *one == address{address_v4::loopback()}, "resolve_one");

    check(!pants::resolve_address("").has_value(), "resolve empty host fails");
  }

  sockaddr_in raw_v4{};
  raw_v4.sin_family = AF_INET;
  raw_v4.sin_port = htons(8080);
  raw_v4.sin_addr.s_addr = htonl(0x0A000001U);
  const auto from_v4 = address::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v4), sizeof(raw_v4));
  check(from_v4.has_value() && *from_v4 == address{make_v4(10, 0, 0, 1)}, "from_sockaddr v4");

  sockaddr_storage storage{};
  socklen_t sockaddr_length = 0;
  const address converted{make_v4(10, 0, 0, 1)};
  check(converted.to_sockaddr(storage, sockaddr_length), "to_sockaddr v4");
  check(sockaddr_length == sizeof(sockaddr_in), "to_sockaddr v4 length");
  check(reinterpret_cast<const sockaddr*>(&storage)->sa_family == AF_INET, "to_sockaddr v4 family");
  const auto v4_roundtrip = address::from_sockaddr(reinterpret_cast<const sockaddr*>(&storage), sockaddr_length);
  check(v4_roundtrip.has_value() && *v4_roundtrip == converted, "to_sockaddr v4 roundtrip");

  sockaddr_in6 raw_v6{};
  raw_v6.sin6_family = AF_INET6;
  raw_v6.sin6_port = htons(443);
  raw_v6.sin6_scope_id = 3;
  raw_v6.sin6_addr.s6_addr[15] = 1;
  const auto from_v6 = address::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v6), sizeof(raw_v6));
  check(from_v6.has_value() && from_v6->is_v6(), "from_sockaddr v6");
  if (from_v6) {
    check(from_v6->as_v6()->scope_id() == 3, "from_sockaddr v6 scope");
    check(from_v6->to_string() == "::1%3", "from_sockaddr v6 address");
  }

  const address v6_with_scope{address_v6{address_v6::bytes_type{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2}, 7}};
  sockaddr_storage v6_storage{};
  socklen_t v6_length = 0;
  check(v6_with_scope.to_sockaddr(v6_storage, v6_length), "to_sockaddr v6");
  check(v6_length == sizeof(sockaddr_in6), "to_sockaddr v6 length");
  const auto* v6_view = reinterpret_cast<const sockaddr_in6*>(&v6_storage);
  check(v6_view->sin6_family == AF_INET6, "to_sockaddr v6 family");
  check(v6_view->sin6_scope_id == 7, "to_sockaddr v6 scope");
  const auto v6_roundtrip = address::from_sockaddr(reinterpret_cast<const sockaddr*>(&v6_storage), v6_length);
  check(v6_roundtrip.has_value() && *v6_roundtrip == v6_with_scope, "to_sockaddr v6 roundtrip");

  check(!address::from_sockaddr(nullptr, 0).has_value(), "from_sockaddr null");
  check(!address::from_sockaddr(reinterpret_cast<const sockaddr*>(&raw_v4), 4).has_value(), "from_sockaddr truncated");
  sockaddr unix_address{};
  unix_address.sa_family = AF_UNIX;
  check(!address::from_sockaddr(&unix_address, sizeof(unix_address)).has_value(), "from_sockaddr unsupported family");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_address ok");
  return 0;
}
