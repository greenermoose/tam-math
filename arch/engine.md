# The engine

## Grammar

Lowest precedence first (`src/engine/parse.c`):

    relation   sum (= ≠ < ≤ > ≥) sum        at most two: 0 < x < 1
    bits       shift (& and or xor) shift
    shift      sum (<< >>) sum
    sum        product (+ -) product
    product    unary (* / mod | nothing) unary
    unary      - + ~ not √ ∛  then power
    power      postfix ^ unary              right to left
    postfix    primary ! % ² ³ °
    primary    number | name | name(args) | (expr) | (a, b[, c]) | |expr|

- A product needs no sign: `2pi`, `3(x+1)`, `x y`. Two plain numbers
  side by side are refused as a typo.
- A function name without brackets takes the implicit product after it:
  `sin 2x` is `sin(2x)`, `sin x / 2` is `sin(x)/2`, and the argument
  stops at the next function name, so `sin x cos x` is a product.
- Greek letters are one-letter names, so `2πr` is `2·π·r`.
- `e` is Euler's number unless digits follow: `2e3` is 2000, `2e` is
  `2·e`.
- A trailing `=` is dropped (`2+3=`). Unclosed brackets are closed by
  the window code before parsing (`autoclose`).
- Parsing depth is limited to 200 levels; deeper input is an error, not
  a crash.

## Numbers and errors

- `tm_num` is `long double`. On x86-64 that is 64 bits of mantissa,
  about 18 to 19 significant digits; 15 are shown.
- Errors are values: evaluation returns NaN and records the first error
  with its position and a message in plain words. Graphs skip NaN
  samples silently.
- Trig in DEG and GRAD gives exact 0, ±1/2 and ±1 at multiples of 30
  degrees; in RAD a result within rounding of zero is zero.
- `x^(p/q)` with a negative `x` and odd `q` is real: `(-8)^(1/3)` is -2.
- `a + b%` is `a × (1 + b/100)`, as on desk calculators.
- `hex()`, `bin()`, `oct()`, `sci()` and `eng()` change only how that
  result is shown.

## Running a line

`tm_run` decides what a line does: `name = expr` assigns, `f(x) = expr`
defines (the definition is checked by evaluating it once), a comparison
gives true or false, anything else is a value stored in `ans`.

## Formatting

`tm_format_num`: integers below 2^64 print every digit; other values
use `%Lg` with the requested significant digits and exponents written
`e20`. Display text groups digits with thin spaces; copied text does not.
