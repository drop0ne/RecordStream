#include "../cpp/recordstream.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
#include <stdexcept>

class Broken : public std::streambuf {
    int_type underflow() override { throw std::ios_base::failure("read failed"); }
};

int main() {
    using namespace recordstream;
    auto skip = [](const Record &) { return false; };
    std::istringstream input("abc\r\nb\nc\xff");
    assert(read(input, 0, skip).status == Status::argument);
    assert(read(input, max_limit + 1, skip).status == Status::argument);
    input.exceptions(std::ios::failbit | std::ios::badbit);
    const auto a = read(input, 3, [](const Record &row) {
        assert(row.number == 1 && row.offset == 0 && row.data == "abc" && row.eol == 2);
        return true;
    });
    assert(a.status == Status::stop && a.bytes == 5 && a.records == 1);
    assert(input.tellg() == 5);
    const auto b = read(input, 3, skip);
    assert(b.status == Status::utf8 && b.error_offset == 3);
    assert(b.records == 1 && b.bytes == 2);
    std::istringstream valid("tail");
    valid.exceptions(std::ios::failbit | std::ios::badbit);
    const auto c = read(valid, 4, skip);
    assert(c.status == Status::ok && c.bytes == 4 && c.records == 1);
    Broken broken;
    std::istream source(&broken);
    assert(read(source, 42, skip).status == Status::io);
    std::istringstream other("abc\n");
    try {
        read(other, 42, [](const Record &) -> bool { throw std::runtime_error("test"); });
        return 1;
    } catch (const std::runtime_error &) {}
    std::cout << "C++ API passed\n";
}
