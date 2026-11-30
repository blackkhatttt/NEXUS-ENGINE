#include "Scripting/NXS/Runtime.h"
#include <iostream>
#include <string>

namespace {
bool expectFailure(const std::string& source, const std::string& expectedMessage) {
    const auto result = nexus::nxs::Runtime{}.execute(source);
    if (result.success) {
        std::cerr << "Expected NXS source to fail, but it succeeded.\n";
        return false;
    }
    if (result.error.find(expectedMessage) == std::string::npos) {
        std::cerr << "Unexpected error: " << result.error << '\n';
        return false;
    }
    return true;
}
}

int main() {
    const std::string validSource = R"NXS(
game "NXS TYPES" start {
    var title Text = "NEXUS"
    var lives Number = 3
    var speed NumberD = 8.5
    var active FalseTrue = true
    var inactive FalseTrue = false
    print(title)
    print(lives)
    print(speed)
    print(active)
    print(inactive)
}
)NXS";

    const auto valid = nexus::nxs::Runtime{}.execute(validSource);
    if (!valid.success || valid.output.size() != 5 ||
        valid.output[0] != "NEXUS" ||
        valid.output[1] != "3" ||
        valid.output[2] != "8.5" ||
        valid.output[3] != "true" ||
        valid.output[4] != "false") {
        std::cerr << "Official NXS types were not accepted correctly.\n";
        if (!valid.error.empty()) std::cerr << valid.error << '\n';
        return 1;
    }

    const std::string boolVariable = R"NXS(
game "INVALID BOOL" start {
    var enabled bool = true
}
)NXS";
    if (!expectFailure(boolVariable, "Unknown NXS type 'bool'")) return 2;

    const std::string boolParameter = R"NXS(
func setEnabled(value bool) {
    print(value)
}
)NXS";
    if (!expectFailure(boolParameter, "Unknown NXS parameter type 'bool'")) return 3;

    std::cout << "NXS official types passed; bool is rejected.\n";
    return 0;
}
