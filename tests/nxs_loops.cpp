#include "Scripting/NXS/Runtime.h"
#include <iostream>
#include <string>
#include <vector>

int main() {
    const std::string source = R"NXS(
game "NXS LOOPS" start {
    var count Number = 0
    While count < 3 {
        count = count + 1
    }
    print(count)

    Repeat 3 {
        print("REPEAT")
    }

    var untilCount Number = 0
    Repeat until untilCount >= 2 {
        untilCount = untilCount + 1
    }
    print(untilCount)

    var outer Number = 0
    While outer < 2 {
        outer = outer + 1
        Repeat 5 {
            stop
            print("SHOULD_NOT_PRINT")
        }
        print(outer)
    }
}
)NXS";
    const auto result = nexus::nxs::Runtime{}.execute(source);
    const std::vector<std::string> expected = {
        "3", "REPEAT", "REPEAT", "REPEAT", "2", "1", "2"
    };
    if (!result.success) {
        std::cerr << "NXS loop test failed at line " << result.errorLine
                  << ": " << result.error << '\n';
        return 1;
    }
    if (result.output != expected) {
        std::cerr << "NXS loop output mismatch.\n";
        for (const auto& line : result.output) std::cerr << line << '\n';
        return 2;
    }

    const auto invalidStop = nexus::nxs::Runtime{}.execute("stop");
    if (invalidStop.success || invalidStop.error.find("inside a loop") == std::string::npos) {
        std::cerr << "NXS accepted stop outside a loop.\n";
        return 3;
    }

    const auto invalidRepeat = nexus::nxs::Runtime{}.execute("Repeat -1 { print(1) }");
    if (invalidRepeat.success) {
        std::cerr << "NXS accepted a negative Repeat count.\n";
        return 4;
    }

    std::cout << "NXS While, Repeat, Repeat until and stop passed.\n";
    return 0;
}
