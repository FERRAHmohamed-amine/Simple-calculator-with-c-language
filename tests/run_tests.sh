#!/bin/sh
# Smoke-test suite for the scientific calculator.
# Run with: make test   (or: ./tests/run_tests.sh)

set -u

SCRIPT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
ROOT_DIR=$(CDPATH= cd "$SCRIPT_DIR/.." && pwd)
CALC="$ROOT_DIR/bin/calc"

if [ ! -x "$CALC" ]; then
    echo "error: $CALC is not built. Run 'make' first." >&2
    exit 2
fi

PASS=0
FAIL=0

# get_result <setup-commands> <expression>
# Runs an optional setup command (newlines allowed) and an expression, and
# returns the last "  = ..." line printed by the calculator.
get_result() {
    setup=$1
    expr=$2
    {
        if [ -n "$setup" ]; then
            printf '%s\n' "$setup"
        fi
        printf '%s\nexit\n' "$expr"
    } | "$CALC" 2>&1 | awk '
        /^  = / {
            sub(/^  = /, "")
            value = $0
        }
        END {
            if (value != "") print value
        }'
}

# get_error <setup-commands> <expression>
get_error() {
    setup=$1
    expr=$2
    {
        if [ -n "$setup" ]; then
            printf '%s\n' "$setup"
        fi
        printf '%s\nexit\n' "$expr"
    } | "$CALC" 2>&1 | awk '
        /Error:/ {
            sub(/^.*Error: /, "Error: ")
            print
            exit
        }'
}

check_value() {
    description=$1
    expression=$2
    expected=$3
    setup=${4-}
    actual=$(get_result "$setup" "$expression")

    if [ "$actual" = "$expected" ]; then
        PASS=$((PASS + 1))
    else
        FAIL=$((FAIL + 1))
        printf 'FAIL: %s\n  expression: %s\n  expected  : %s\n  actual    : %s\n' \
            "$description" "$expression" "$expected" "$actual"
    fi
}

check_error() {
    description=$1
    expression=$2
    needle=$3
    setup=${4-}
    actual=$(get_error "$setup" "$expression")

    case "$actual" in
        *"$needle"*)
            PASS=$((PASS + 1))
            ;;
        *)
            FAIL=$((FAIL + 1))
            printf 'FAIL: %s\n  expression: %s\n  expected error containing: %s\n  actual error            : %s\n' \
                "$description" "$expression" "$needle" "$actual"
            ;;
    esac
}

check_contains() {
    description=$1
    haystack=$2
    needle=$3

    case "$haystack" in
        *"$needle"*)
            PASS=$((PASS + 1))
            ;;
        *)
            FAIL=$((FAIL + 1))
            printf 'FAIL: %s\n  expected output to contain: %s\n' \
                "$description" "$needle"
            ;;
    esac
}

check_not_contains() {
    description=$1
    haystack=$2
    needle=$3

    case "$haystack" in
        *"$needle"*)
            FAIL=$((FAIL + 1))
            printf 'FAIL: %s\n  expected output NOT to contain: %s\n' \
                "$description" "$needle"
            ;;
        *)
            PASS=$((PASS + 1))
            ;;
    esac
}

# ---------------------------------------------------------------------------
# Banner, prompt, and the headline example
# ---------------------------------------------------------------------------

banner=$(printf 'exit\n' | "$CALC" 2>&1)
check_contains "startup banner shows calculator name" "$banner" "SCIENTIFIC CALCULATOR"
check_contains "startup banner shows default DEG mode" "$banner" "Angle mode : DEG (degrees)"
check_contains "prompt format is calc [DEG] > " "$banner" "calc [DEG] > "

check_value "headline example" \
    "ln(e^2) + sqrt(16) * sin(30) + 5!" "124"

# ---------------------------------------------------------------------------
# Precedence, associativity, unary minus, implicit multiplication, formatting
# ---------------------------------------------------------------------------

check_value "multiplication before addition" "2 + 3 * 4" "14"
check_value "parentheses first" "(2 + 3) * 4" "20"
check_value "power is right associative" "2^3^2" "512"
check_value "unary minus below power" "-2^2" "-4"
check_value "parenthesised negative base" "(-2)^2" "4"
check_value "negative exponent" "2^-3" "0.125"
check_value "negative exponent with power" "2^-3^2" "0.001953125"
check_value "modulo" "17 % 5" "2"
check_value "unary minus addition" "-5 + 2^3" "3"
check_value "double unary minus" "--5" "5"
check_value "factorial precedence" "3!^2" "36"
check_value "power with factorial exponent" "2^3!" "64"
check_value "negative factorial syntax" "-3!" "-6"

check_value "implicit multiplication with pi" "2pi" "6.283185307"
check_value "implicit multiplication with parentheses" "3(4+5)" "27"
check_value "implicit multiplication with function" "2sin(30)" "1"
check_value "adjacent parenthesised factors" "(1+2)(3+4)" "21"
check_value "chained implicit multiplication" "2(3)(4)" "24"
check_value "implicit multiplication with sqrt" "2sqrt(9)" "6"
check_value "function followed by function" "sqrt(16)sin(30)" "2"
check_value "power binds before implicit multiplication" "2pi^2" "19.7392088"
check_value "implicit multiplication left to right" "1/2pi" "1.570796327"

check_value "scientific notation" "2e3" "2000"
check_value "e constant times two" "2e" "5.436563657"
check_value "constant e with explicit operator" "2*e+3" "8.436563657"
check_value "leading decimal point" ".5" "0.5"
check_value "single digit" "7" "7"
check_value "ten significant digits and trimmed zeros" "0.1 + 0.2" "0.3"
check_value "one third rounds to ten digits" "1/3" "0.3333333333"
check_value "trailing zeros trimmed" "2.5000" "2.5"
check_value "negative zero normalised" "-0" "0"

# ---------------------------------------------------------------------------
# Ans variable
# ---------------------------------------------------------------------------

check_value "Ans starts at zero" "Ans + 1" "1"
check_value "Ans stores the previous result" "Ans * 2" "10" "5"
check_value "Ans usable after a function" "Ans + 1" "4" "sqrt(9)"

# ---------------------------------------------------------------------------
# Powers, roots, logarithms, exponentials
# ---------------------------------------------------------------------------

check_value "sqrt" "sqrt(16)" "4"
check_value "sqrt irrational" "sqrt(2)" "1.414213562"
check_value "cbrt of negative" "cbrt(-27)" "-3"
check_value "root" "root(3,27)" "3"
check_value "odd root of negative" "root(3,-8)" "-2"
check_value "fifth root of negative" "root(5,-32)" "-2"
check_value "root order is (n, x)" "root(4,81)" "3"
check_value "sqr" "sqr(5)" "25"
check_value "cube" "cube(-3)" "-27"

check_value "ln(e)" "ln(e)" "1"
check_value "log base 10" "log(1000)" "3"
check_value "logb base 2" "logb(2,1024)" "10"
check_value "logb fractional base" "logb(0.5,2)" "-1"
check_value "exp" "exp(1)" "2.718281828"
check_value "10^x" "10^3" "1000"
check_value "e^x" "e^2" "7.389056099"
check_value "exp equals e^x" "exp(2)" "7.389056099"

# ---------------------------------------------------------------------------
# Trigonometry, hyperbolic functions, DEG/RAD
# ---------------------------------------------------------------------------

check_value "sin 30 degrees" "sin(30)" "0.5"
check_value "cos 60 degrees" "cos(60)" "0.5"
check_value "tan 45 degrees" "tan(45)" "1"
check_value "sin 180 degrees snaps to zero" "sin(180)" "0"
check_value "cos 90 degrees snaps to zero" "cos(90)" "0"
check_value "asin in degrees" "asin(0.5)" "30"
check_value "acos in degrees" "acos(0.5)" "60"
check_value "atan in degrees" "atan(1)" "45"
check_value "sinh" "sinh(1)" "1.175201194"
check_value "cosh" "cosh(1)" "1.543080635"
check_value "tanh" "tanh(0)" "0"

check_value "RAD mode sin(pi/2)" "sin(pi/2)" "1" "rad"
check_value "RAD mode cos(pi)" "cos(pi)" "-1" "rad"
check_value "RAD mode sin(pi) snaps to zero" "sin(pi)" "0" "rad"
check_value "RAD mode cos(pi/2) snaps to zero" "cos(pi/2)" "0" "rad"
check_value "RAD mode asin" "asin(1)" "1.570796327" "rad"
check_value "RAD mode atan" "atan(1)" "0.7853981634" "rad"
check_value "RAD mode tan" "tan(pi/4)" "1" "rad"
check_value "small RAD sine is preserved" "sin(1e-13)" "1e-13" "rad"
check_value "DEG mode small sine is preserved" "sin(1e-13)" "1.745329252e-15"

# ---------------------------------------------------------------------------
# Combinatorics and rounding
# ---------------------------------------------------------------------------

check_value "fact function" "fact(5)" "120"
check_value "postfix factorial" "5!" "120"
check_value "zero factorial" "0!" "1"
check_value "double factorial operator" "3!!" "720"
check_value "nPr" "nPr(5,2)" "20"
check_value "nCr" "nCr(5,2)" "10"
check_value "nCr known value" "nCr(52,5)" "2598960"
check_value "nCr / nPr" "nCr(10,3)/nPr(10,3)" "0.1666666667"

check_value "abs" "abs(-5)" "5"
check_value "floor negative" "floor(-2.1)" "-3"
check_value "ceil negative" "ceil(-2.1)" "-2"
check_value "round half away from zero (positive)" "round(2.5)" "3"
check_value "round half away from zero (negative)" "round(-2.5)" "-3"

# ---------------------------------------------------------------------------
# Case-insensitivity and constants
# ---------------------------------------------------------------------------

check_value "function names are case-insensitive" "SQRT(16)" "4"
check_value "mixed-case trig" "SiN(30) + CoS(60)" "1"
check_value "mixed-case nPr" "NpR(5,2)" "20"
check_value "pi constant" "pi" "3.141592654"
check_value "e constant" "e" "2.718281828"
check_value "Ans is case-insensitive" "ans + 1" "6" "5"

# ---------------------------------------------------------------------------
# Number-base conversions
# ---------------------------------------------------------------------------

check_value "hex" "hex(255)" "0xFF"
check_value "bin" "bin(10)" "0b1010"
check_value "oct" "oct(64)" "0o100"
check_value "dec" "dec(255)" "255"
check_value "hex zero" "hex(0)" "0x0"
check_value "hex negative" "hex(-255)" "-0xFF"
check_value "bin negative" "bin(-10)" "-0b1010"
check_value "dec allows fractions" "dec(3.5)" "3.5"
check_value "dec resets base" "dec(hex(255))" "255"
check_value "hex overrides inner base" "hex(dec(255))" "0xFF"
check_value "arithmetic keeps hex display" "hex(255) + 1" "0x100"
check_value "Ans remains numeric after hex" "Ans + 1" "256" "hex(255)"

# ---------------------------------------------------------------------------
# Math errors
# ---------------------------------------------------------------------------

check_error "division by zero" "5/0" "Division by zero"
check_error "modulo by zero" "5%0" "Modulo by zero"
check_error "zero to a negative power" "0^-1" "Division by zero"
check_error "ln of negative" "ln(-5)" "ln() requires a positive argument"
check_error "ln of zero" "ln(0)" "ln() requires a positive argument"
check_error "log of negative" "log(-1)" "log() requires a positive argument"
check_error "logb invalid base" "logb(1,5)" "base must be positive and not equal to 1"
check_error "sqrt of negative" "sqrt(-4)" "sqrt() is undefined for negative numbers"
check_error "root of negative with even index" "root(2,-4)" "root() with even index is undefined for negative numbers"
check_error "root with zero index" "root(0,4)" "root() index must be a positive integer"
check_error "root with fractional index" "root(2.5,4)" "root() index must be a positive integer"
check_error "negative base fractional exponent" "(-8)^(1/3)" "non-integer exponent"
check_error "zero to zero" "0^0" "0^0 is undefined"
check_error "asin domain" "asin(2)" "asin() requires an argument in [-1, 1]"
check_error "acos domain" "acos(-1.5)" "acos() requires an argument in [-1, 1]"
check_error "tan undefined in degrees" "tan(90)" "tan() is undefined at 90 + k*180 degrees"
check_error "negative factorial" "(-3)!" "factorial is undefined for negative numbers"
check_error "non-integer factorial" "2.5!" "factorial requires a non-negative integer"
check_error "factorial overflow" "fact(171)" "Overflow: factorial"
check_error "exp overflow" "exp(1000)" "Overflow: exp()"
check_error "power overflow" "10^400" "Overflow: power"
check_error "cosh overflow" "cosh(1000)" "Overflow: cosh()"
check_error "nPr r greater than n" "nPr(3,5)" "nPr() requires r <= n"
check_error "nCr negative argument" "nCr(-1,2)" "nCr() requires non-negative integer arguments"
check_error "hex non-integer argument" "hex(2.5)" "require an integer argument"
check_error "base conversion of fractional result" "hex(255)/2" "base conversion requires an integer result"
check_error "base conversion out of range" "bin(1e20)" "supports integers up to 2^53"

# ---------------------------------------------------------------------------
# Syntax errors
# ---------------------------------------------------------------------------

check_error "missing closing parenthesis" "(2+3" "missing ')'"
check_error "unmatched closing parenthesis" "2+3)" "unmatched ')'"
check_error "missing operand" "2+" "expected an operand"
check_error "missing operator between numbers" "2 3" "missing operator?"
check_error "double operator" "2**3" "expected an operand, found '*'"
check_error "empty parentheses" "()" "expected an operand, found ')'"
check_error "unknown function" "foo(2)" "unknown function 'foo'"
check_error "unknown identifier" "x+1" "unknown identifier 'x'"
check_error "function without parentheses" "sin 30" "expected '(' after function 'sin'"
check_error "missing comma between arguments" "root(3 27)" "expected ',' or ')'"
check_error "too few arguments" "root(3)" "expects 2 arguments"
check_error "too many arguments" "sin(30,2)" "expects 1 argument"
check_error "empty argument list" "sin()" "expects 1 argument"
check_error "number literal overflow" "1e999" "number literal is out of range"
check_error "invalid character" "2 @ 3" "unexpected character '@'"

# ---------------------------------------------------------------------------
# Memory commands
# ---------------------------------------------------------------------------

memory_out=$(printf '%s\n' \
    'mc' '10' 'm+' '4' 'm-' 'MR*2' 'mr' 'm+ 5' 'mr' 'mc' 'mr' 'exit' \
    | "$CALC" 2>&1)
check_contains "M+ adds Ans to memory" "$memory_out" "= 12"
check_contains "MR command shows memory" "$memory_out" "M = 6"
check_contains "m+ with explicit expression" "$memory_out" "M = 11"
check_contains "MC clears memory" "$memory_out" "Memory cleared (M = 0)."

mr_expr_out=$(printf '%s\n' '10' 'm+' 'MR + 5' 'exit' | "$CALC" 2>&1)
check_contains "MR with spaces is parsed as an expression" "$mr_expr_out" "= 15"

memory_case_out=$(printf '%s\n' '1+2' 'M+' 'MR' 'MC' 'exit' | "$CALC" 2>&1)
check_contains "memory commands are case-insensitive" "$memory_case_out" "M = 3"

memory_overflow_out=$(printf '%s\n' '1e308' 'm+' 'm+' 'mr' 'exit' | "$CALC" 2>&1)
check_contains "memory overflow reports an error" "$memory_overflow_out" "Error: Overflow: memory value is too large"
check_contains "memory overflow leaves memory unchanged" "$memory_overflow_out" "M = 1e+308"

# ---------------------------------------------------------------------------
# History: store, display, wrap at 20, clear
# ---------------------------------------------------------------------------

history_out=$(printf '%s\n' '1+1' '2+2' 'history' 'exit' | "$CALC" 2>&1)
check_contains "history lists first entry" "$history_out" "1+1  = 2"
check_contains "history lists second entry" "$history_out" "2+2  = 4"
check_contains "history shows index" "$history_out" "#1"
check_contains "history shows timestamp" "$history_out" "["

history_clear_out=$(printf '%s\n' '1+1' 'history clear' 'history' 'exit' | "$CALC" 2>&1)
check_contains "history clear command" "$history_clear_out" "Calculation history cleared."
check_contains "history empty after clear" "$history_clear_out" "Calculation history is empty."

clear_out=$(printf '%s\n' '1+1' 'clear' 'history' 'exit' | "$CALC" 2>&1)
check_contains "clear empties history" "$clear_out" "Calculation history is empty."

wrap_out=$(
    {
        i=1
        while [ "$i" -le 22 ]; do
            printf '%s+0\n' "$i"
            i=$((i + 1))
        done
        printf 'history\nexit\n'
    } | "$CALC" 2>&1
)
check_not_contains "history no longer contains 1+0" "$(printf '%s\n' "$wrap_out" | awk '/  #/')" "  1+0  = 1"
check_not_contains "history no longer contains 2+0" "$(printf '%s\n' "$wrap_out" | awk '/  #/')" "  2+0  = 2"
check_contains "history contains oldest kept entry 3+0" "$(printf '%s\n' "$wrap_out" | awk '/  #/')" "  3+0  = 3"
check_contains "history contains newest entry 22+0" "$(printf '%s\n' "$wrap_out" | awk '/  #/')" "  22+0  = 22"

# ---------------------------------------------------------------------------
# Mode and command handling
# ---------------------------------------------------------------------------

mode_out=$(printf '%s\n' 'mode' 'sin(pi/2)' 'deg' 'sin(30)' 'exit' | "$CALC" 2>&1)
check_contains "mode toggles prompt to RAD" "$mode_out" "calc [RAD] > "
check_contains "mode toggles to RAD radians" "$mode_out" "Angle mode switched to RAD."
check_contains "mode toggle affects trig" "$mode_out" "= 1"
check_contains "deg command confirmation" "$mode_out" "Angle mode set to DEG (degrees)."
check_contains "deg command affects trig" "$mode_out" "= 0.5"

mode_arg_out=$(printf '%s\n' 'mode rad' 'mode deg' 'quit' | "$CALC" 2>&1)
check_contains "mode rad sets RAD" "$mode_arg_out" "Angle mode set to RAD"
check_contains "mode deg sets DEG" "$mode_arg_out" "Angle mode set to DEG"
check_contains "quit exits with goodbye" "$mode_arg_out" "Goodbye."

help_out=$(printf '%s\n' 'HELP' 'exit' | "$CALC" 2>&1)
check_contains "help lists commands" "$help_out" "COMMANDS"
check_contains "help lists functions" "$help_out" "FUNCTIONS"
check_contains "commands are case-insensitive" "$help_out" "Powers/roots"

eof_out=$(printf '2+2' | "$CALC" 2>&1)
check_contains "EOF without trailing newline is evaluated" "$eof_out" "= 4"

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------

printf '\n%d passed, %d failed\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ]
