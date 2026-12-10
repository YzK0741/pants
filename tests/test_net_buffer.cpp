#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

import net.buffer;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

std::string_view view_of(const pants::buffer& value) {
  const auto view = value.view();
  return {view.data(), view.size()};
}

} // namespace

int main() {
  using pants::buffer;

  buffer basic;
  check(basic.empty(), "buffer starts empty");
  basic.append("abc", 3);
  check(basic.size() == 3 && !basic.empty(), "append size");
  check(view_of(basic) == "abc", "append view");

  char out[8]{};
  check(basic.read(out, 2) == 2 && std::memcmp(out, "ab", 2) == 0, "read two bytes");
  check(basic.size() == 1, "size after read");

  basic.append("xyz", 3);
  check(view_of(basic) == "cxyz", "append after read");

  basic.prepend("-", 1);
  check(view_of(basic) == "-cxyz", "prepend");

  buffer reserved(64);
  check(reserved.capacity() >= 64, "reserve capacity");

  buffer numbers;
  numbers.write_le<std::uint32_t>(0x01020304U);
  const auto little = numbers.view();
  check(little.size() == 4, "write_le size");
  check(static_cast<unsigned char>(little[0]) == 0x04U && static_cast<unsigned char>(little[1]) == 0x03U
            && static_cast<unsigned char>(little[2]) == 0x02U && static_cast<unsigned char>(little[3]) == 0x01U,
        "write_le bytes");
  const auto read_little = numbers.read_le<std::uint32_t>();
  check(read_little.has_value() && *read_little == 0x01020304U, "read_le roundtrip");

  numbers.write_be<std::int32_t>(-2);
  const auto big = numbers.view();
  check(big.size() == 4 && static_cast<unsigned char>(big[0]) == 0xFFU
            && static_cast<unsigned char>(big[3]) == 0xFEU,
        "write_be bytes");
  const auto read_big = numbers.read_be<std::int32_t>();
  check(read_big.has_value() && *read_big == -2, "read_be roundtrip");

  numbers.write_le<std::uint16_t>(0xABCDU);
  const auto read_u16 = numbers.read_le<std::uint16_t>();
  check(read_u16.has_value() && *read_u16 == 0xABCDU, "read_le u16");

  numbers.write_le<std::uint64_t>(0x1122334455667788ULL);
  const auto read_u64 = numbers.read_le<std::uint64_t>();
  check(read_u64.has_value() && *read_u64 == 0x1122334455667788ULL, "read_le u64");

  check(!numbers.read_le<std::uint32_t>().has_value(), "read_le on empty");

  buffer text;
  text.write_string("hello");
  const auto greeting = text.read_string();
  check(greeting.has_value() && *greeting == "hello", "string roundtrip");

  buffer truncated;
  truncated.write_le<std::uint32_t>(5U);
  truncated.append("abc", 3);
  check(!truncated.read_string().has_value(), "read_string insufficient");

  buffer consumed;
  consumed.append("x", 1);
  char single = 0;
  check(consumed.read(&single, 1) == 1 && consumed.empty(), "consume clears buffer");

  buffer cleared;
  cleared.append("abc", 3);
  cleared.clear();
  check(cleared.empty() && cleared.size() == 0, "clear");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("net_buffer ok");
  return 0;
}
