#include "Scripting/NXS/Runtime.h"
#include <iostream>
#include <string>
#include <vector>

int main() {
 const std::string source = R"NXS(
game "NXS ARRAYS" start {
    arry numbers = [10, 20, 30, "four"]
    print(numbers.talk())
    print(numbers.find(20))
    numbers.add(50)
    numbers.delete(0)
    numbers.erase("four")
    print(numbers)
    numbers.eraseall()
    print(numbers.talk())
}
)NXS";
 const auto result = nexus::nxs::Runtime{}.execute(source);
 if (!result.success) {
  std::cerr << "NXS array test failed at line " << result.errorLine << ": " << result.error << '\n';
  return 1;
 }
 const std::vector<std::string> expected = {"4", "true", "[20, 30, 50]", "0"};
 if (result.output != expected) {
  std::cerr << "NXS array output mismatch.\n";
  for (const auto& line : result.output) std::cerr << line << '\n';
  return 2;
 }
 const auto invalid = nexus::nxs::Runtime{}.execute("arry values = [1]\nvalues.delete(4)");
 if (invalid.success) {
  std::cerr << "NXS accepted an out-of-range array index.\n";
  return 3;
 }
 std::cout << "NXS arrays passed.\n";
 return 0;
}
