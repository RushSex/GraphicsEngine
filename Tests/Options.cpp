#include "Tests/Check.hpp"
#include "Tools/Preview/Options.hpp"
#include <initializer_list>
#include <string_view>

namespace ge::test {
static void testOptions() {
    auto parse = [](std::initializer_list<std::string_view> args) { return preview::parseOptions(args); };
    const auto defaults = parse({});
    require(defaults && defaults->height() == 720 && defaults->frames == 1, "Invalid preview defaults");
    const auto trench = parse({"-6", "4", "1280", "4", "-.35", "10.32", ".065", ".71", "7.65", "-.22"});
    require(trench && trench->camera.inspectBed && trench->turn < 0 && trench->frames == 4,
            "Invalid trench preset");
    require(!parse({"-2147483648"}), "Integer overflow accepted");
    require(!parse({"1", "0"}), "Invalid frame count");
    require(!parse({"1", "2", "320xyz"}), "Trailing junk accepted");
    require(!parse({"1", "2", "320", "nan"}), "NaN accepted");
    require(!parse({"1", "2", "320", "0", "2"}), "Partial pose accepted");
    require(!parse({"1", "2", "320", "0", "0", "1", "0", "0", "1"}), "Singular pitch accepted");
    require(!parse({"1", "2", "320", "0", "0", "1", "inf", ".7", "2"}), "Infinite yaw accepted");
}
} // namespace ge::test

int main() {
    return ge::test::run(ge::test::testOptions);
}
