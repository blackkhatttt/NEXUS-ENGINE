#include "Scripting/NXS/Runtime.h"
#include <iostream>
#include <string>

int main() {
 const std::string source = R"NXS(
game "NXS FUNCTIONS" start {
    func move(x Number, y Number) {
        print("PLAYER MOVED")
        print("X: " + x)
        print("Y: " + y)
    }

    move(10, 5)
}
)NXS";
 const nexus::nxs::ExecutionResult result = nexus::nxs::Runtime{}.execute(source);
 if (!result.success) {
  std::cerr << "NXS function test failed at line " << result.errorLine << ": " << result.error << '\n';
  return 1;
 }
 if (result.output.size() != 3 ||
     result.output[0] != "PLAYER MOVED" ||
     result.output[1] != "X: 10" ||
     result.output[2] != "Y: 5") {
  std::cerr << "NXS function output did not match expectations.\n";
  for (const auto& line : result.output) std::cerr << line << '\n';
  return 2;
 }
 const auto invalid = nexus::nxs::Runtime{}.execute(
     "func setSpeed(speed NumberD) { print(speed) }\nsetSpeed(5)");
 if (invalid.success) {
  std::cerr << "NXS accepted an argument with the wrong type.\n";
  return 3;
 }
 std::cout << "NXS typed functions passed.\n";
 return 0;
}
