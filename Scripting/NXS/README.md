# NXS Runtime

NXS is the game scripting language used by NEXUS ENGINE. This first C++ runtime supports the project header, start block, typed variables, assignment, printing, comments and plus expressions.

## Example

\`\`\`nxs
game "NEXUS PROJECT" start {
    # Project greeting
    var title Text = "Hello from NXS"
    var lives Number = 3
    var speed NumberD = 8.4
    var active FalseTrue = true
    print(title)
    print("Lives: " + lives)
    print("Speed: " + speed)
    lives = 5
    print("Updated lives: " + lives)
}
\`\`\`

## Supported features
- Text stores strings.
- Number stores integers.
- NumberD stores decimal numbers.
- FalseTrue stores true or false and is the only boolean type name in NXS.
- `bool` is not an NXS type or an alias; declarations and function parameters using it are rejected.
- Variable declarations use var name Type = value.
- Existing variables can be assigned new values of the same type.
- print(expression) writes a value to engine output.
- + concatenates text or adds numeric values.
- # begins a line comment.
- Newlines and semicolons separate statements.

## Functions

NXS supports typed, void functions. Functions are declared with `func`, parameters use the existing NXS types, and calls use the function name followed by arguments:

```nxs
func move(x Number, y Number) {
    print("PLAYER MOVED")
    print("X: " + x)
    print("Y: " + y)
}

move(10, 5)
```

Functions currently have local parameter/local-variable scope and do not return values. Arguments are checked against their declared types and argument count. Function calls are available after the function has been declared in the script.

## C++ API
Use nexus::nxs::Runtime::execute(source) for in-memory source or executeFile(path) for a .nxs file. nexus::Engine exposes runNXS() and runNXSFile() and forwards script output and errors to the engine logger.

Scene-node access, components, functions, conditions, loops, imports and engine callbacks are future milestones.


## Arrays

NXS arrays use the reserved declaration keyword `arry` and zero-based indexes:

```nxs
arry numbers = [10, 20, 30]
numbers.add(40)
numbers.delete(0)
numbers.erase(20)
print(numbers.talk())
print(numbers.find(30))
numbers.eraseall()
```

Arrays may contain values of different supported types. The current methods are
`add(value)`, `delete(index)`, `erase(value)`, `talk()` (returns a `Number`
count), `find(value)` (returns `FalseTrue`), and `eraseall()`.

## Loops

NXS supports loop blocks with braces:

```nxs
var count Number = 0
While count < 3 {
    count = count + 1
}

Repeat 3 {
    print("HELLO")
}

Repeat until count >= 5 {
    count = count + 1
}

While count < 10 {
    stop
}
```

- `While condition { ... }` repeats while its condition is true.
- `Repeat count { ... }` repeats an exact number of times; count must be a non-negative `Number`.
- `Repeat until condition { ... }` repeats until the condition becomes true.
- `stop` exits the nearest enclosing loop. It is an error outside a loop.
- Loop bodies can contain nested loops and conditional blocks.
- A loop is limited to 100,000 iterations per execution to prevent an accidental endless run from freezing the runtime.
