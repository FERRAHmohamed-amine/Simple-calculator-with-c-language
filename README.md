# Scientific Calculator (C11)

A Casio-style command-line scientific calculator written in portable C11.
It replaces the original single-file, menu-driven `simple_calculator.c` with a
modular expression evaluator, a proper terminal REPL, scientific functions,
angle modes, memory registers, number-base conversion, and calculation
history.

```
============================================================
  SCIENTIFIC CALCULATOR  |  Casio-style C11 Edition
============================================================
  Angle mode : DEG (degrees)
  Precision  : up to 10 significant digits
  Commands   : help, mode, deg, rad, history, clear, mc, mr, m+, m-, exit
  Examples   : 2pi + 3(4+5)  |  ln(e^2) + sqrt(16) * sin(30) + 5!
  Type help to see all commands, functions and syntax notes.
------------------------------------------------------------
calc [DEG] > ln(e^2) + sqrt(16) * sin(30) + 5!
  ln(e^2) + sqrt(16) * sin(30) + 5!
  = 124
```

## Overview

The calculator accepts complete mathematical expressions instead of asking for
one operator and two numbers. Each line goes through a small, well-defined
pipeline:

1. **Lexer (`src/lexer.c`)** - converts the input string into numbers,
   identifiers, operators, parentheses, commas, and postfix `!` tokens.
   Decimal numbers may use a leading dot (`.5`) and scientific notation
   (`1.5e-3`).
2. **Parser / evaluator (`src/parser.c`)** - a recursive-descent parser with
   explicit precedence levels. It handles parentheses, function calls and
   arity checks, right-associative powers, unary minus, postfix factorial, and
   implicit multiplication. The expression is evaluated during the parse.
3. **Math operations (`src/math_ops.c`)** - all scientific functions, degree /
   radian conversion, domain validation, overflow detection (`errno`,
   `isnan`, `isinf`), and result formatting.
4. **Memory and history (`src/memory.c`)** - the `M` register, `Ans`, and a
   circular buffer containing the last 20 successful calculations.
5. **REPL (`src/main.c`)** - startup banner, status prompt, command dispatch,
   help, and output formatting.

Only the ISO C standard library and `libm` are used. There are no POSIX-only
APIs (no `strdup`, `getline`, `strcasecmp`, or `unistd.h`).

## Features

- Full expression evaluator with parentheses and conventional precedence.
- Right-associative power (`2^3^2 = 512`), unary plus/minus (`-2^2 = -4`),
  modulo (`%`), and postfix factorial (`5!`).
- Implicit multiplication: `2pi`, `3(4+5)`, `2sin(30)`, `(1+2)(3+4)`,
  `2sqrt(9)`, `2Ans`, `2MR`.
- Case-insensitive functions, constants, variables, and commands.
- `Ans` variable holding the previous successful result.
- `DEG` / `RAD` angle modes with the active mode shown in the prompt:
  `calc [DEG] > ` or `calc [RAD] > `.
- 29 functions: roots and powers, logarithms and exponentials, trigonometry,
  hyperbolics, combinatorics, rounding, and number-base conversion.
- Independent memory register with `M+`, `M-`, `MR`, and `MC`.
- Number-base output for `HEX`, `BIN`, `OCT`, and `DEC`.
- History of the last 20 calculations with a sequence number, `HH:MM:SS`
  timestamp, expression, and result.
- Clean error messages for division by zero, domain errors, overflow, invalid
  syntax, unknown names, and wrong argument counts. Errors never crash the
  program and never overwrite `Ans` or memory.
- Output rounded to at most 10 significant digits with trailing zeros removed
  (`-0` is displayed as `0`).

## Project Structure

```
.
├── Makefile
├── README.md
├── .gitignore
├── src
│   ├── main.c        # REPL, commands, banner/help, UI loop
│   ├── lexer.c       # tokenizer
│   ├── lexer.h
│   ├── parser.c      # recursive-descent parser and evaluator
│   ├── parser.h
│   ├── math_ops.c    # scientific functions, angle modes, error checks
│   ├── math_ops.h
│   ├── memory.c      # memory register, Ans, history
│   └── memory.h
└── tests
    └── run_tests.sh  # automated smoke tests
```

The old `simple_calculator.c` has been removed; its functionality is now
provided by the modular implementation above and by `bin/calc`.

## Build and Run

### Requirements

- A C11 compiler (`gcc` is used by default)
- `make`
- The standard math library (`-lm`)

### Commands

```sh
make          # builds bin/calc using gcc -std=c11 -Wall -Wextra -Werror -O2 ... -lm
./bin/calc    # start the interactive REPL
make test     # build if needed, then run tests/run_tests.sh
make clean    # remove build/ and bin/
```

The build is warning-free under `-Wall -Wextra -Werror` and uses
`-std=c11` with no compiler extensions.

## Usage Examples

### Interactive session

```text
$ ./bin/calc
============================================================
  SCIENTIFIC CALCULATOR  |  Casio-style C11 Edition
============================================================
  Angle mode : DEG (degrees)
  Precision  : up to 10 significant digits
  Commands   : help, mode, deg, rad, history, clear, mc, mr, m+, m-, exit
  Examples   : 2pi + 3(4+5)  |  ln(e^2) + sqrt(16) * sin(30) + 5!
  Type help to see all commands, functions and syntax notes.
------------------------------------------------------------
calc [DEG] > ln(e^2) + sqrt(16) * sin(30) + 5!
  ln(e^2) + sqrt(16) * sin(30) + 5!
  = 124
calc [DEG] > 3(4+5) + 2pi
  3(4+5) + 2pi
  = 33.28318531
calc [DEG] > nCr(10, 3) / nPr(10, 3)
  nCr(10, 3) / nPr(10, 3)
  = 0.1666666667
calc [DEG] > mode
  Angle mode switched to RAD.
calc [RAD] > sin(pi/2)
  sin(pi/2)
  = 1
calc [RAD] > 5/0
  Error: Division by zero
calc [RAD] > hex(255) + 1
  hex(255) + 1
  = 0x100
calc [RAD] > exit
  Goodbye.
```

### Sample expressions

| Expression | Result | Note |
| --- | --- | --- |
| `ln(e^2) + sqrt(16) * sin(30) + 5!` | `124` | DEG mode |
| `-5 + 2^3` | `3` | unary minus and power |
| `2^3^2` | `512` | power is right-associative |
| `-2^2` | `-4` | power binds tighter than unary minus |
| `2^-3` | `0.125` | signed exponent |
| `2pi` | `6.283185307` | implicit multiplication |
| `3(4+5)` | `27` | implicit multiplication |
| `2sin(30)` | `1` | implicit multiplication |
| `17 % 5` | `2` | modulo |
| `5!` / `fact(5)` | `120` | factorial |
| `root(3, -8)` | `-2` | odd root of a negative number |
| `logb(2, 1024)` | `10` | logarithm with arbitrary base |
| `nCr(52, 5)` | `2598960` | combinatorics |
| `hex(255) + 1` | `0x100` | hexadecimal output |
| `0.1 + 0.2` | `0.3` | 10-significant-digit formatting |
| `Ans + 1` | previous result plus one | updated after every successful calculation |

## Syntax and Precedence

From highest to lowest precedence:

| Level | Operators / forms | Associativity | Notes |
| --- | --- | --- | --- |
| 1 | `( ... )`, function calls | - | grouping and argument lists |
| 2 | `x!` | postfix | factorial; `3!! = (3!)! = 720` |
| 3 | `^` | right | `2^3^2 = 2^(3^2) = 512` |
| 4 | unary `+`, unary `-` | right | `-2^2 = -(2^2) = -4`; `2^-3 = 0.125` |
| 5 | `*`, `/`, `%`, implicit multiplication | left | `1/2pi = (1/2) * pi` |
| 6 | `+`, `-` | left | `10 - 3 - 2 = 5` |

### Implicit multiplication

An identifier (constant, variable, function, or `MR`) or an opening `(`
immediately following a factor multiplies that factor:

- `2pi` = `2 * pi`
- `3(4+5)` = `3 * 9`
- `2sin(30)` = `2 * sin(30)` (DEG mode: `1`)
- `(1+2)(3+4)` = `21`
- `2sqrt(9)` = `6`
- `2MR` = `2 * memory`

Implicit multiplication has the same precedence as explicit `*` and `/` and
is evaluated left to right, so `1/2pi` means `(1/2) * pi`, not `1/(2*pi)`.
Use parentheses when a different grouping is intended. A number directly
after another number is not implicit multiplication: `2 3` is reported as a
syntax error (missing operator).

### Number literals and the constant `e`

- Integers and decimals: `42`, `3.14`, `.5`, `1.`
- Scientific notation: `1e3` = `1000`, `2.5e-4` = `0.00025`
- The constant `e` is recognized when `e`/`E` is **not** a valid exponent
  marker (not followed by an optional sign and digits). Thus `2e` is `2 * e`,
  while `2e3` is the number `2000`. Write `2*e+3` for clarity when mixing the
  constant with addition.

## Supported Functions

Function and constant names are case-insensitive: `SQRT(16)`, `Sin(30)`, and
`nPr(5, 2)` are all valid. Arguments are separated by commas.

### Powers and roots

| Function | Description | Example |
| --- | --- | --- |
| `sqrt(x)` | square root; `x >= 0` | `sqrt(16)` = `4` |
| `cbrt(x)` | cube root; accepts negatives | `cbrt(-27)` = `-3` |
| `root(n, x)` | n-th root of `x`; positive integer `n` | `root(3, 27)` = `3` |
| `sqr(x)` | `x` squared | `sqr(5)` = `25` |
| `cube(x)` | `x` cubed | `cube(-3)` = `-27` |

### Logarithms and exponentials

| Function / syntax | Description | Example |
| --- | --- | --- |
| `ln(x)` | natural logarithm; `x > 0` | `ln(e)` = `1` |
| `log(x)` | base-10 logarithm; `x > 0` | `log(1000)` = `3` |
| `logb(base, x)` | logarithm of `x` in `base`; `base > 0`, `base != 1`, `x > 0` | `logb(2, 1024)` = `10` |
| `exp(x)` | `e^x` | `exp(1)` = `2.718281828` |
| `10^x` | powers of ten via `^` | `10^3` = `1000` |
| `e^x` | powers of `e` via `^` | `e^2` = `7.389056099` |

### Trigonometry and hyperbolic functions

Forward and inverse trigonometric functions respect the current angle mode
(`DEG` by default). Hyperbolic functions always use real-valued definitions
and are not affected by the angle mode.

| Function | Description | DEG example | RAD example |
| --- | --- | --- | --- |
| `sin(x)` | sine | `sin(30)` = `0.5` | `sin(pi/2)` = `1` |
| `cos(x)` | cosine | `cos(60)` = `0.5` | `cos(pi)` = `-1` |
| `tan(x)` | tangent; undefined at `90 + k*180` degrees | `tan(45)` = `1` | `tan(pi/4)` = `1` |
| `asin(x)` | inverse sine; `-1 <= x <= 1` | `asin(0.5)` = `30` | `asin(1)` = `1.570796327` |
| `acos(x)` | inverse cosine; `-1 <= x <= 1` | `acos(0.5)` = `60` | `acos(0)` = `1.570796327` |
| `atan(x)` | inverse tangent | `atan(1)` = `45` | `atan(1)` = `0.7853981634` |
| `sinh(x)` | hyperbolic sine | - | `sinh(1)` = `1.175201194` |
| `cosh(x)` | hyperbolic cosine | - | `cosh(0)` = `1` |
| `tanh(x)` | hyperbolic tangent | - | `tanh(0)` = `0` |

Tiny floating-point residues at exact zeros (for example `sin(pi)` or
`cos(90)` in DEG mode) are snapped to `0`, while legitimately small results
such as `sin(1e-13)` are preserved.

### Combinatorics and miscellaneous

| Function / syntax | Description | Example |
| --- | --- | --- |
| `fact(x)` or `x!` | factorial of a non-negative integer up to 170 | `fact(5)` = `5!` = `120` |
| `nPr(n, r)` | permutations, `n! / (n-r)!` | `nPr(5, 2)` = `20` |
| `nCr(n, r)` | combinations, `n! / (r!(n-r)!)` | `nCr(5, 2)` = `10` |
| `abs(x)` | absolute value | `abs(-5)` = `5` |
| `floor(x)` | round down | `floor(-2.1)` = `-3` |
| `ceil(x)` | round up | `ceil(-2.1)` = `-2` |
| `round(x)` | round to nearest, halves away from zero | `round(-2.5)` = `-3` |

`nPr` and `nCr` require non-negative integer arguments `n`, `r <= n`, and
values no larger than `1e9`. Results that would exceed the `double` range are
reported as overflow errors.

### Constants and variables

| Name | Meaning |
| --- | --- |
| `pi` | `3.141592653589793...` |
| `e` | `2.718281828459045...` |
| `Ans` | result of the previous successful calculation (initially `0`) |
| `MR` | independent memory register (initially `0`); see below |

### Number-base conversion

| Function | Output format | Example |
| --- | --- | --- |
| `hex(x)` | hexadecimal with `0x` prefix, uppercase digits | `hex(255)` = `0xFF` |
| `bin(x)` | binary with `0b` prefix | `bin(10)` = `0b1010` |
| `oct(x)` | octal with `0o` prefix | `oct(64)` = `0o100` |
| `dec(x)` | decimal (default) | `dec(255)` = `255` |

`hex`, `bin`, and `oct` validate that their argument is an integer in the
exactly representable range `[-2^53, 2^53]`, return the numeric value
unchanged, and mark the final displayed result to use that base. Arithmetic
can therefore continue before display:

```text
calc [DEG] > hex(255) + 1
  hex(255) + 1
  = 0x100
calc [DEG] > dec(hex(255)) * 2
  dec(hex(255)) * 2
  = 510
```

The requested base applies to the final formatted result. If arithmetic under
a non-decimal base produces a non-integer or out-of-range value, the display
step reports an error (`hex(255)/2` is an example). `Ans` always stores the
numeric value, so the next calculation in decimal mode or without a base hint
uses decimal display. Use `dec(...)` around an expression to force decimal
display. Negative values are shown in sign-magnitude form (`hex(-255)` =
`-0xFF`).

## Commands

Commands are case-insensitive and may have leading/trailing whitespace.
Anything that is not a command is evaluated as an expression.

| Command | Description |
| --- | --- |
| `help` | Show the command, operator, function, and syntax reference. |
| `mode` | Toggle angle mode between DEG and RAD (and show the new mode). |
| `mode deg` / `mode rad` | Set the angle mode explicitly. |
| `deg` / `rad` | Set the angle mode to degrees / radians. |
| `history` | Display the last 20 calculations with index, timestamp, expression, and result. |
| `history clear` | Clear all history entries. |
| `clear` | Clear all history entries. |
| `mc` | Clear memory (`M = 0`). |
| `mr` | Print the current memory value as `M = ...`. |
| `m+ [expr]` | Add `Ans` (or the evaluated `expr`) to memory and print the new `M`. |
| `m- [expr]` | Subtract `Ans` (or the evaluated `expr`) from memory and print the new `M`. |
| `exit` / `quit` | Leave the calculator (EOF / Ctrl-D also exits cleanly). |

### Memory details

- `m+` and `m-` with no argument use the current `Ans` value. With an
  argument, they evaluate that expression without changing `Ans` or history.
- `MR` inside an expression recalls memory, so `MR * 2`, `MR + 5`, and
  `2MR` work. A line containing only `mr` is treated as the command that
  prints the memory value.
- The memory register holds an ordinary real number; it is not restricted to
  integers.
- Memory and history are session-local and start fresh each time the program
  starts.

```text
calc [DEG] > 12 * 3
  12 * 3
  = 36
calc [DEG] > m+
  M = 36
calc [DEG] > 4
  4
  = 4
calc [DEG] > m-
  M = 32
calc [DEG] > MR * 2
  MR * 2
  = 64
calc [DEG] > mr
  M = 32
```

### History details

- Only successful calculations are stored; syntax and math errors are not.
- Each entry records a sequential `#id`, a local-time `HH:MM:SS` timestamp,
  the expression text, and the formatted result.
- The buffer holds 20 entries. After 20 calculations, adding a new entry
  discards the oldest one (the displayed `#id` keeps increasing).
- `clear` and `history clear` reset the list and its numbering for the
  session.

## Error Handling

Errors are printed as `Error: <message>` and return to the prompt. `Ans`,
memory, and history remain unchanged by a failed calculation.

| Error class | Example input | Example message |
| --- | --- | --- |
| Division / modulo by zero | `5/0`, `5%0`, `0^-1` | `Division by zero`, `Modulo by zero` |
| Logarithm domain | `ln(-5)`, `log(0)`, `logb(1,5)` | `Domain error: ln() requires a positive argument` |
| Root domain | `sqrt(-4)`, `root(2,-4)`, `root(4,-16)`, `root(0,4)` | `Domain error: sqrt() is undefined for negative numbers`; `Domain error: root() with even index is undefined for negative numbers` |
| Inverse trig domain | `asin(2)`, `acos(-1.5)` | `Domain error: asin() requires an argument in [-1, 1]` |
| Power domain | `(-8)^(1/3)`, `0^0` | `Domain error: negative base with a non-integer exponent` |
| Factorial domain | `(-3)!`, `2.5!` | `Domain error: factorial is undefined for negative numbers` |
| DEG tangent singularity | `tan(90)` | `Domain error: tan() is undefined at 90 + k*180 degrees` |
| Overflow | `exp(1000)`, `10^400`, `fact(171)`, `1e999` | `Overflow: exp() result is too large` |
| Syntax | `(2+3`, `2+3)`, `2+`, `2 3`, `2**3` | `Syntax error at position ...` |
| Unknown name | `foo(2)`, `x+1` | `Syntax error at position 1: unknown function 'foo'` |
| Wrong arity / missing parentheses | `sin()`, `root(3)`, `sin 30` | `Syntax error: function 'root' expects 2 arguments, but received 1` |
| Base conversion misuse | `hex(2.5)`, `hex(255)/2`, `bin(1e20)` | `Domain error: base conversion requires an integer result` |

Overflow and domain checks are applied after every operation using `errno`,
`isnan`, and `isinf`, so a non-finite value can never leak into a result,
`Ans`, memory, or history. A final guard in the evaluator refuses to return
any non-finite value.

## Parser Design Notes

The grammar implemented in `src/parser.c` is:

```text
expression -> term ( ('+' | '-') term )*
term       -> unary ( ('*' | '/' | '%') unary
                    | implicit-multiply unary )*
unary      -> ('+' | '-') unary | power
power      -> postfix ( '^' unary )?          (right associative)
postfix    -> primary ( '!' )*
primary    -> NUMBER
            | IDENT '(' arguments ')'          (function call)
            | constant | Ans | MR
            | '(' expression ')'
```

Key details:

- **Recursive descent** keeps precedence and associativity explicit in the
  function names (`parse_expression`, `parse_term`, `parse_unary`,
  `parse_power`, `parse_postfix`, `parse_primary`).
- **Power right-associativity** comes from parsing the exponent with
  `parse_unary`; this also permits signed exponents such as `2^-3`.
- **Unary minus** is parsed one level below power, so `-2^2` is `-(2^2)`.
- **Implicit multiplication** is recognized in `parse_term` when the next
  token after a factor is an identifier or `(`. A following number is not
  accepted, which preserves `2 3` as a syntax error.
- **Function calls** collect generic arguments first so errors can report the
  exact expected and received counts (`sin()` -> 1 expected, 0 received).
- **Lexer positions** are stored on every token (0-based internally, reported
  1-based), and the lexer puts an `END` sentinel in the token list for simple
  lookahead. Expressions are limited to 1024 characters and 255 tokens so
  recursion depth and buffers are bounded.

## Testing

Run the included suite:

```sh
make test
```

`tests/run_tests.sh` feeds scripted sessions to `bin/calc` and checks 179
assertions covering:

- precedence, associativity, unary minus, implicit multiplication, factorial
  precedence, scientific notation, and decimal formatting;
- `Ans`, constants, every scientific function category, both angle modes, and
  case-insensitivity;
- number-base conversion, including arithmetic under a non-decimal display
  base and error cases;
- memory commands and expressions using `MR`;
- history, including the 20-entry limit, clearing, and timestamps;
- mode commands, help, command case-insensitivity, EOF handling, and the
  startup banner/prompt;
- division by zero, domain errors, overflow, arity errors, and malformed
  syntax.

Additional manual test expressions:

```text
ln(e^2) + sqrt(16) * sin(30) + 5!
-5 + 2^3
2pi + 3(4+5)
root(5, -32) + logb(0.5, 2)
5! + nCr(10, 3) - nPr(5, 2)
sin(30)^2 + cos(30)^2
1/3 + 2/3
rad
sin(pi/2) + cos(pi)
deg
hex(255) + 1
history
```

## Design Notes and Limitations

- **Floating point:** calculations use IEEE-754 `double`; results are shown
  with up to 10 significant digits (`%.10g`). Very large/small results switch
  to scientific notation. This is a numerical calculator, not a symbolic
  algebra system, so `1/3 + 2/3` is displayed as `1` by rounding rather than
  exact rational arithmetic.
- **Real numbers only:** there is no complex-number support. Expressions such
  as `sqrt(-4)` or `(-8)^(1/3)` report domain errors; use `cbrt(-8)` or
  `root(3, -8)` for real odd roots of negative numbers.
- **No persistence:** memory, `Ans`, and history exist for the current session
  only. Nothing is written to disk.
- **Single variable:** `Ans` is the only variable; user-defined variables and
  multi-character names other than the supported constants/functions are not
  part of the grammar.
- **Bounded input:** expressions are limited to 1024 characters and 255
  tokens; overlong input is rejected with a clear error rather than
  overflowing fixed buffers.
- **Unicode symbols:** input is ASCII; use `pi`, `*`, `/`, and `-` rather than
  `π`, `×`, `÷`, or typographic minus signs.
