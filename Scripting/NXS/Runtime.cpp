#include "Runtime.h"
#include "Lexer.h"
#include <charconv>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace nexus::nxs {
namespace {
struct ArrayValue;
using Value = std::variant<std::string, std::int64_t, double, bool, std::shared_ptr<ArrayValue>>;
struct ArrayValue { std::vector<Value> values; };

struct FunctionParameter {
 std::string name;
 std::string type;
};
struct FunctionDefinition {
 std::vector<FunctionParameter> parameters;
 std::vector<Token> body;
};

std::string lower(std::string value) {
 for (char& c : value) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
 return value;
}
std::string valueToString(const Value& value) {
 if (const auto* text = std::get_if<std::string>(&value)) return *text;
 if (const auto* number = std::get_if<std::int64_t>(&value)) return std::to_string(*number);
 if (const auto* decimal = std::get_if<double>(&value)) { std::ostringstream stream; stream << *decimal; return stream.str(); }
 if (const auto* boolean = std::get_if<bool>(&value)) return *boolean ? "true" : "false";
 if (const auto* array = std::get_if<std::shared_ptr<ArrayValue>>(&value)) {
  std::string output = "[";
  for (std::size_t i = 0; i < (*array)->values.size(); ++i) {
   if (i) output += ", ";
   output += valueToString((*array)->values[i]);
  }
  return output + "]";
 }
 return {};
}
bool isNumeric(const Value& value) {
 return std::holds_alternative<std::int64_t>(value) || std::holds_alternative<double>(value);
}
double numericValue(const Value& value) {
 if (const auto* integer = std::get_if<std::int64_t>(&value)) return static_cast<double>(*integer);
 return std::get<double>(value);
}

class Parser final {
 struct ParseError { std::string message; std::size_t line; };
public:
 explicit Parser(std::vector<Token> tokens,
                 std::unordered_map<std::string, FunctionDefinition> functions = {},
                 std::unordered_map<std::string, Value> initialVariables = {},
                 std::unordered_map<std::string, std::string> initialTypes = {},
                 std::size_t loopDepth = 0)
  : tokens_(std::move(tokens)), functions_(std::move(functions)),
    variables_(std::move(initialVariables)), types_(std::move(initialTypes)),
    loopDepth_(loopDepth) {}
 ExecutionResult run() {
  ExecutionResult result;
  try {
   skipSeparators();
   if (checkIdentifier("game")) {
    advance();
    if (!check(TokenType::String)) fail("Expected a project name after 'game'.");
    result.projectName = advance().lexeme;
    skipSeparators();
    consumeIdentifier("start", "Expected 'start' after the project name.");
   }
   skipSeparators();
   const bool hasBlock = match(TokenType::LeftBrace);
   while (!isAtEnd() && !stopRequested_ && !(hasBlock && check(TokenType::RightBrace))) {
    skipSeparators();
    if (hasBlock && check(TokenType::RightBrace)) break;
    if (isAtEnd()) break;
    statement(result, true);
    if (!check(TokenType::Separator) && !(hasBlock && check(TokenType::RightBrace)) && !isAtEnd())
     fail("Expected a new line or ';' after the statement.");
   }
   if (hasBlock) consume(TokenType::RightBrace, "Expected '}' to close the start block.");
   skipSeparators();
   if (!isAtEnd()) fail("Unexpected content after the start block.");
   result.success = true;
  } catch (const ParseError& error) {
   result.error = error.message;
   result.errorLine = error.line;
  }
  return result;
}
private:
 [[noreturn]] void fail(const std::string& message) const { throw ParseError{message, peek().line}; }
 const Token& peek() const { return tokens_[current_]; }
 const Token& previous() const { return tokens_[current_ - 1]; }
 bool isAtEnd() const { return peek().type == TokenType::End; }
 bool check(TokenType type) const { return peek().type == type; }
 const Token& advance() { if (!isAtEnd()) ++current_; return previous(); }
 bool match(TokenType type) { if (!check(type)) return false; advance(); return true; }
 bool checkIdentifier(const std::string& keyword) const { return check(TokenType::Identifier) && lower(peek().lexeme) == keyword; }
 bool matchIdentifier(const std::string& keyword) { if (!checkIdentifier(keyword)) return false; advance(); return true; }
 void consumeIdentifier(const std::string& keyword, const std::string& message) { if (!checkIdentifier(keyword)) fail(message); advance(); }
 void consume(TokenType type, const std::string& message) { if (!check(type)) fail(message); advance(); }
 void skipSeparators() { while (match(TokenType::Separator)) {} }

 void defineFunction(bool execute) {
  advance();
  if (!check(TokenType::Identifier)) fail("Expected a function name after 'func'.");
  const std::string name = advance().lexeme;
  if (functions_.contains(name)) fail("Function '" + name + "' is already declared.");
  consume(TokenType::LeftParen, "Expected '(' after function name.");

  FunctionDefinition definition;
  std::unordered_set<std::string> parameterNames;
  if (!check(TokenType::RightParen)) {
   while (true) {
    if (!check(TokenType::Identifier)) fail("Expected a parameter name.");
    FunctionParameter parameter;
    parameter.name = advance().lexeme;
    if (!parameterNames.insert(parameter.name).second)
     fail("Duplicate function parameter '" + parameter.name + "'.");
    if (!check(TokenType::Identifier)) fail("Expected a parameter type.");
    parameter.type = lower(advance().lexeme);
    if (parameter.type != "text" && parameter.type != "number" &&
        parameter.type != "numberd" && parameter.type != "falsetrue")
     fail("Unknown NXS parameter type '" + parameter.type +
          "'. Supported types: Text, Number, NumberD and FalseTrue.");
    definition.parameters.push_back(std::move(parameter));
    if (!match(TokenType::Comma)) break;
   }
  }
  consume(TokenType::RightParen, "Expected ')' after function parameters.");
  consume(TokenType::LeftBrace, "Expected '{' before function body.");

  std::size_t depth = 1;
  while (!isAtEnd() && depth > 0) {
   Token token = advance();
   if (token.type == TokenType::LeftBrace) ++depth;
   else if (token.type == TokenType::RightBrace) --depth;
   if (depth > 0) definition.body.push_back(std::move(token));
  }
  if (depth != 0) fail("Expected '}' to close function body.");
  definition.body.push_back({TokenType::End, "", peek().line, peek().column});
  if (execute) functions_.emplace(name, std::move(definition));
 }

 std::vector<Token> captureLoopBlock() {
  consume(TokenType::LeftBrace, "Expected '{' before loop body.");
  std::vector<Token> body;
  std::size_t depth = 1;
  while (!isAtEnd() && depth > 0) {
   Token token = advance();
   if (token.type == TokenType::LeftBrace) ++depth;
   else if (token.type == TokenType::RightBrace) --depth;
   if (depth > 0) body.push_back(std::move(token));
  }
  if (depth != 0) fail("Expected '}' to close loop body.");
  body.push_back({TokenType::End, "", peek().line, peek().column});
  return body;
 }

 bool executeLoopBody(const std::vector<Token>& body, ExecutionResult& result) {
  Parser nested(body, functions_, variables_, types_, loopDepth_ + 1);
  nested.constants_ = constants_;
  ExecutionResult nestedResult = nested.run();
  if (!nestedResult.success) fail(nestedResult.error);
  variables_ = std::move(nested.variables_);
  types_ = std::move(nested.types_);
  constants_ = std::move(nested.constants_);
  functions_ = std::move(nested.functions_);
  result.output.insert(result.output.end(), nestedResult.output.begin(), nestedResult.output.end());
  return nested.stopRequested_;
 }

 void whileLoop(ExecutionResult& result, bool execute) {
  advance();
  const std::size_t conditionStart = current_;
  const bool firstCondition = readCondition();
  const std::size_t conditionEnd = current_;
  const auto body = captureLoopBlock();
  const std::size_t loopEnd = current_;
  if (!execute) return;
  std::size_t iterations = 0;
  bool condition = firstCondition;
  while (condition) {
   if (++iterations > 100000) fail("While loop exceeded the 100000-iteration safety limit.");
   if (executeLoopBody(body, result)) break;
   current_ = conditionStart;
   condition = readCondition();
   current_ = loopEnd;
  }
 }

 void repeatLoop(ExecutionResult& result, bool execute) {
  advance();
  if (matchIdentifier("until")) {
   const std::size_t conditionStart = current_;
   const bool firstCondition = readCondition();
   const std::size_t conditionEnd = current_;
   const auto body = captureLoopBlock();
   const std::size_t loopEnd = current_;
   if (!execute || firstCondition) return;
   std::size_t iterations = 0;
   bool done = false;
   while (!done) {
    if (++iterations > 100000) fail("Repeat until loop exceeded the 100000-iteration safety limit.");
    if (executeLoopBody(body, result)) break;
    current_ = conditionStart;
    done = readCondition();
    current_ = conditionEnd;
   }
   return;
  }
  Value countValue = expression();
  if (!std::holds_alternative<std::int64_t>(countValue))
   fail("Repeat expects a Number count or 'until' followed by a condition.");
  const std::int64_t count = std::get<std::int64_t>(countValue);
  if (count < 0) fail("Repeat count cannot be negative.");
  const auto body = captureLoopBlock();
  if (!execute) return;
  if (count > 100000) fail("Repeat count exceeds the 100000-iteration safety limit.");
  for (std::int64_t i = 0; i < count; ++i) {
   if (executeLoopBody(body, result)) break;
  }
 }

 void callFunction(ExecutionResult& result, bool execute) {
  const std::string name = advance().lexeme;
  consume(TokenType::LeftParen, "Expected '(' after function name.");
  std::vector<Value> arguments;
  if (!check(TokenType::RightParen)) {
   while (true) {
    arguments.push_back(expression());
    if (!match(TokenType::Comma)) break;
   }
  }
  consume(TokenType::RightParen, "Expected ')' after function arguments.");
  if (!execute) return;

  const auto found = functions_.find(name);
  if (found == functions_.end()) fail("Unknown function '" + name + "'.");
  const FunctionDefinition& function = found->second;
  if (arguments.size() != function.parameters.size())
   fail("Function '" + name + "' expects " +
        std::to_string(function.parameters.size()) + " argument(s), received " +
        std::to_string(arguments.size()) + ".");

  std::unordered_map<std::string, Value> localVariables;
  std::unordered_map<std::string, std::string> localTypes;
  for (std::size_t i = 0; i < arguments.size(); ++i) {
   const FunctionParameter& parameter = function.parameters[i];
   validateType(parameter.type, arguments[i]);
   localVariables.emplace(parameter.name, std::move(arguments[i]));
   localTypes.emplace(parameter.name, parameter.type);
  }

  Parser nested(function.body, functions_, std::move(localVariables), std::move(localTypes), 0);
  ExecutionResult nestedResult = nested.run();
  if (!nestedResult.success)
   fail("In function '" + name + "': " + nestedResult.error);
  result.output.insert(result.output.end(),
                       nestedResult.output.begin(), nestedResult.output.end());
 }

 void defineArray(bool execute) {
  advance();
  if (!check(TokenType::Identifier)) fail("Expected an array name after 'arry'.");
  const std::string name = advance().lexeme;
  consume(TokenType::Equal, "Expected '=' before the array values.");
  consume(TokenType::LeftBracket, "Expected '[' to begin an array.");
  auto array = std::make_shared<ArrayValue>();
  if (!check(TokenType::RightBracket)) {
   while (true) {
    array->values.push_back(expression());
    if (!match(TokenType::Comma)) break;
   }
  }
  consume(TokenType::RightBracket, "Expected ']' after array values.");
  if (execute) {
   if (variables_.contains(name)) fail("Variable '" + name + "' is already declared.");
   variables_.emplace(name, array);
   types_.emplace(name, "arry");
  }
 }

 bool valuesEqual(const Value& a, const Value& b) const {
  if (isNumeric(a) && isNumeric(b)) return numericValue(a) == numericValue(b);
  if (a.index() != b.index()) return false;
  if (const auto* value = std::get_if<std::string>(&a)) return *value == std::get<std::string>(b);
  if (const auto* value = std::get_if<bool>(&a)) return *value == std::get<bool>(b);
  if (const auto* value = std::get_if<std::int64_t>(&a)) return *value == std::get<std::int64_t>(b);
  return false;
 }

 void arrayMethodStatement(bool execute) {
  const std::string name = advance().lexeme;
  advance(); // dot
  if (!check(TokenType::Identifier)) fail("Expected an array method after '.'.");
  const std::string method = lower(advance().lexeme);
  consume(TokenType::LeftParen, "Expected '(' after array method.");
  std::vector<Value> args;
  if (!check(TokenType::RightParen)) {
   while (true) {
    args.push_back(expression());
    if (!match(TokenType::Comma)) break;
   }
  }
  consume(TokenType::RightParen, "Expected ')' after array method arguments.");
  if (!execute) return;
  const auto found = variables_.find(name);
  if (found == variables_.end()) fail("Unknown array '" + name + "'.");
  auto* arrayPtr = std::get_if<std::shared_ptr<ArrayValue>>(&found->second);
  if (!arrayPtr) fail("'" + name + "' is not an array.");
  auto& values = (*arrayPtr)->values;
  if (method == "add") {
   if (args.size() != 1) fail("Array method add() expects one value.");
   values.push_back(std::move(args[0]));
  } else if (method == "delete") {
   if (args.size() != 1 || !std::holds_alternative<std::int64_t>(args[0]))
    fail("Array method delete() expects one Number index.");
   const auto index = std::get<std::int64_t>(args[0]);
   if (index < 0 || static_cast<std::size_t>(index) >= values.size())
    fail("Array delete() index is out of range.");
   values.erase(values.begin() + index);
  } else if (method == "erase") {
   if (args.size() != 1) fail("Array method erase() expects one value.");
   const auto item = std::find_if(values.begin(), values.end(),
    [&](const Value& value) { return valuesEqual(value, args[0]); });
   if (item != values.end()) values.erase(item);
  } else if (method == "eraseall") {
   if (!args.empty()) fail("Array method eraseall() does not accept arguments.");
   values.clear();
  } else {
   fail("Unknown array method '" + method + "'. Supported methods: add, delete, erase and eraseall.");
  }
 }

 void statement(ExecutionResult& result, bool execute) {
  if (checkIdentifier("func")) { defineFunction(execute); return; }
  if (checkIdentifier("while")) { whileLoop(result, execute); return; }
  if (checkIdentifier("repeat")) { repeatLoop(result, execute); return; }
  if (checkIdentifier("stop")) {
   advance();
   if (loopDepth_ == 0) fail("'stop' can only be used inside a loop.");
   stopRequested_ = true;
   return;
  }
  if (checkIdentifier("arry")) { defineArray(execute); return; }
  if (checkIdentifier("if")) { conditional(result, execute); return; }
  if (checkIdentifier("eif") || checkIdentifier("else")) fail("'eif' and 'else' must follow an 'if' block.");
  if (checkIdentifier("print")) {
   advance();
   consume(TokenType::LeftParen, "Expected '(' after print.");
   Value value = expression();
   consume(TokenType::RightParen, "Expected ')' after print value.");
   if (execute) result.output.push_back(valueToString(value));
   return;
  }
  if (checkIdentifier("var") || checkIdentifier("const")) {
   const bool isConstant = checkIdentifier("const");
   advance();
   if (!check(TokenType::Identifier)) fail("Expected a variable name after declaration.");
   const std::string name = advance().lexeme;
   if (!check(TokenType::Identifier)) fail("Expected a type: Text, Number, NumberD or FalseTrue.");
   const std::string type = lower(advance().lexeme);
   consume(TokenType::Equal, "Expected '=' before the variable value.");
   Value value = expression();
   validateType(type, value);
   if (execute) {
    if (variables_.contains(name)) fail("Variable '" + name + "' is already declared.");
    variables_.emplace(name, std::move(value));
    types_.emplace(name, type);
    if (isConstant) constants_.insert(name);
   }
   return;
  }
  if (check(TokenType::Identifier) && current_ + 2 < tokens_.size() &&
      tokens_[current_ + 1].type == TokenType::Dot) {
   arrayMethodStatement(execute);
   return;
  }
  if (check(TokenType::Identifier) && current_ + 1 < tokens_.size() &&
      tokens_[current_ + 1].type == TokenType::LeftParen) {
   callFunction(result, execute);
   return;
  }
  if (check(TokenType::Identifier)) {
   const std::string name = advance().lexeme;
   consume(TokenType::Equal, "Expected '=' after variable name.");
   Value value = expression();
   if (execute) {
    const auto found = variables_.find(name);
    if (found == variables_.end()) fail("Unknown variable '" + name + "'.");
    if (constants_.contains(name)) fail("Cannot assign to constant '" + name + "'.");
    validateType(types_.at(name), value);
    found->second = std::move(value);
   }
   return;
  }
  fail("Unknown statement. Supported statements: var, const, arry, print(), func, function calls, array methods, if, eif and else.");
 }

 void conditional(ExecutionResult& result, bool parentExecute) {
  consumeIdentifier("if", "Expected 'if'.");
  const bool firstCondition = readCondition();
  bool branchTaken = parentExecute && firstCondition;
  parseBlock(result, branchTaken);
  bool sawElse = false;
  while (true) {
   const std::size_t beforeSeparators = current_;
   skipSeparators();
   if (matchIdentifier("eif")) {
    if (sawElse) fail("'eif' cannot appear after 'else'.");
    const bool conditionValue = readCondition();
    const bool runBranch = parentExecute && !branchTaken && conditionValue;
    parseBlock(result, runBranch);
    branchTaken = branchTaken || runBranch;
    continue;
   }
   if (matchIdentifier("else")) {
    if (sawElse) fail("Only one 'else' block is allowed.");
    sawElse = true;
    const bool runBranch = parentExecute && !branchTaken;
    parseBlock(result, runBranch);
    branchTaken = true;
    continue;
   }
   current_ = beforeSeparators;
   break;
  }
 }

 void parseBlock(ExecutionResult& result, bool execute) {
  consume(TokenType::LeftBrace, "Expected '{' after condition.");
  skipSeparators();
  while (!isAtEnd() && !check(TokenType::RightBrace)) {
   statement(result, execute);
   skipSeparators();
  }
  consume(TokenType::RightBrace, "Expected '}' to close the conditional block.");
 }

 bool readCondition() {
  if (match(TokenType::LeftParen)) {
   const bool value = conditionOr();
   consume(TokenType::RightParen, "Expected ')' after condition.");
   return value;
  }
  return conditionOr();
 }

 bool conditionOr() {
  bool value = conditionAnd();
  while (matchIdentifier("or")) {
   const bool right = conditionAnd();
   value = value || right;
  }
  return value;
 }
 bool conditionAnd() {
  bool value = conditionNot();
  while (matchIdentifier("and")) {
   const bool right = conditionNot();
   value = value && right;
  }
  return value;
 }
 bool conditionNot() {
  if (matchIdentifier("not")) return !conditionNot();
  if (match(TokenType::LeftParen)) {
   const bool value = conditionOr();
   consume(TokenType::RightParen, "Expected ')' after grouped condition.");
   return value;
  }
  return comparison();
 }
 bool comparison() {
  Value left = expression();
  const TokenType op = peek().type;
  if (op == TokenType::EqualEqual || op == TokenType::BangEqual ||
      op == TokenType::Greater || op == TokenType::GreaterEqual ||
      op == TokenType::Less || op == TokenType::LessEqual) {
   advance();
   Value right = expression();
   bool equal = false;
   bool less = false;
   bool greater = false;
   if (isNumeric(left) && isNumeric(right)) {
    const double a = numericValue(left), b = numericValue(right);
    equal = a == b; less = a < b; greater = a > b;
   } else if (left.index() == right.index()) {
    if (const auto* a = std::get_if<std::string>(&left)) {
     const auto& b = std::get<std::string>(right);
     equal = *a == b; less = *a < b; greater = *a > b;
    } else if (const auto* a = std::get_if<bool>(&left)) {
     const bool b = std::get<bool>(right);
     equal = *a == b; less = !*a && b; greater = *a && !b;
    }
   } else fail("Comparison requires values of compatible types.");
   switch (op) {
    case TokenType::EqualEqual: return equal;
    case TokenType::BangEqual: return !equal;
    case TokenType::Greater: return greater;
    case TokenType::GreaterEqual: return greater || equal;
    case TokenType::Less: return less;
    case TokenType::LessEqual: return less || equal;
    default: break;
   }
  }
  if (const auto* boolean = std::get_if<bool>(&left)) return *boolean;
  fail("A condition must use a comparison or a FalseTrue value.");
 }

 void validateType(const std::string& type, const Value& value) const {
  const bool known = type == "text" || type == "number" || type == "numberd" || type == "falsetrue";
  if (!known) fail("Unknown NXS type '" + type +
                   "'. Supported types: Text, Number, NumberD and FalseTrue.");
  const bool valid =
   (type == "text" && std::holds_alternative<std::string>(value)) ||
   (type == "number" && std::holds_alternative<std::int64_t>(value)) ||
   (type == "numberd" && std::holds_alternative<double>(value)) ||
   (type == "falsetrue" && std::holds_alternative<bool>(value));
  if (!valid) fail("Value does not match the declared type '" + type + "'.");
 }

 Value expression() {
  Value left = primary();
  while (match(TokenType::Plus)) {
   Value right = primary();
   if (std::holds_alternative<std::string>(left) || std::holds_alternative<std::string>(right))
    left = valueToString(left) + valueToString(right);
   else if (std::holds_alternative<std::int64_t>(left) && std::holds_alternative<std::int64_t>(right))
    left = std::get<std::int64_t>(left) + std::get<std::int64_t>(right);
   else if (isNumeric(left) && isNumeric(right))
    left = numericValue(left) + numericValue(right);
   else fail("The '+' operator requires text or numeric values.");
  }
  return left;
 }
 Value primary() {
  if (match(TokenType::String)) return previous().lexeme;
  if (match(TokenType::Number)) {
   const std::string& text = previous().lexeme;
   if (text.find('.') != std::string::npos) {
    try { return std::stod(text); } catch (...) { fail("Invalid decimal number."); }
   }
   std::int64_t number = 0;
   const auto parsed = std::from_chars(text.data(), text.data() + text.size(), number);
   if (parsed.ec != std::errc{}) fail("Invalid integer number.");
   return number;
  }
  if (checkIdentifier("true")) { advance(); return true; }
  if (checkIdentifier("false")) { advance(); return false; }
  if (match(TokenType::LeftBracket)) {
   auto array = std::make_shared<ArrayValue>();
   if (!check(TokenType::RightBracket)) {
    while (true) {
     array->values.push_back(expression());
     if (!match(TokenType::Comma)) break;
    }
   }
   consume(TokenType::RightBracket, "Expected ']' after array values.");
   return array;
  }
  if (match(TokenType::Identifier)) {
   const std::string name = previous().lexeme;
   const auto found = variables_.find(name);
   if (found == variables_.end()) fail("Unknown variable '" + name + "'.");
   Value value = found->second;
   if (match(TokenType::Dot)) {
    if (!check(TokenType::Identifier)) fail("Expected an array method after '.'.");
    const std::string method = lower(advance().lexeme);
    consume(TokenType::LeftParen, "Expected '(' after array method.");
    std::vector<Value> args;
    if (!check(TokenType::RightParen)) {
     while (true) {
      args.push_back(expression());
      if (!match(TokenType::Comma)) break;
     }
    }
    consume(TokenType::RightParen, "Expected ')' after array method arguments.");
    auto* arrayPtr = std::get_if<std::shared_ptr<ArrayValue>>(&value);
    if (!arrayPtr) fail("'" + name + "' is not an array.");
    const auto& values = (*arrayPtr)->values;
    if (method == "talk") {
     if (!args.empty()) fail("Array method talk() does not accept arguments.");
     return static_cast<std::int64_t>(values.size());
    }
    if (method == "find") {
     if (args.size() != 1) fail("Array method find() expects one value.");
     return std::any_of(values.begin(), values.end(),
      [&](const Value& item) { return valuesEqual(item, args[0]); });
    }
    fail("Unknown array expression method '" + method + "'. Supported methods: talk and find.");
   }
   return value;
  }
  fail("Expected a value: text, number, true, false or variable.");
 }
 std::vector<Token> tokens_;
 std::size_t current_ = 0;
 std::unordered_map<std::string, FunctionDefinition> functions_;
 std::unordered_map<std::string, Value> variables_;
 std::unordered_map<std::string, std::string> types_;
 std::unordered_set<std::string> constants_;
 std::size_t loopDepth_ = 0;
 bool stopRequested_ = false;
};
}

ExecutionResult Runtime::execute(std::string_view source) const {
 Lexer lexer(source);
 auto tokens = lexer.tokenize();
 for (const Token& token : tokens) {
  if (token.type == TokenType::End && token.lexeme == "Unterminated string")
   return {false, {}, {}, "Unterminated string.", token.line};
  if (token.type == TokenType::End && token.lexeme.rfind("Unexpected", 0) == 0)
   return {false, {}, {}, token.lexeme, token.line};
 }
 return Parser(std::move(tokens)).run();
}

ExecutionResult Runtime::executeFile(const std::string& path) const {
 std::ifstream file(path, std::ios::binary);
 if (!file) return {false, {}, {}, "Could not open NXS file: " + path, 0};
 std::ostringstream contents;
 contents << file.rdbuf();
 return execute(contents.str());
}
}
