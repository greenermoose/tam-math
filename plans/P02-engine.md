# P02: Engine (PH02)

- **Status:** implemented in 0.1.0 (2026-11-30)
- **Goal:** parse what people type and paste from other calculators,
  evaluate it in long double with clear errors, and print results
  readably. No toolkit code, so `-e` and the tests use it directly.

## Versions

- **0.1.0**
  - Tokenizer for × · ÷ − ≤ ≥ ≠ √ ∛ ² ³ ° π θ, `**`, `0x`/`0b`/`0o`.
  - Recursive-descent parser with implicit products and bare function
    arguments (`sin 2x`), chained comparisons, tuples and `|x|`.
  - Evaluation with RAD/DEG/GRAD, exact trig at multiples of 30
    degrees, real odd roots of negatives, desk-calculator percent.
  - Over 60 functions; variables, `ans`, memory, user functions.
  - Formatting: every digit of integers below 2^64, 15 significant
    digits otherwise, `sci`/`eng`, bases, thin-space digit groups.
  - `tam-math -e EXPR ...`.

## Acceptance

- `tests/test_engine.c` passes (153 checks), also under sanitizers.
- `tests/cli.sh` passes.

## Dependencies

libtam (arena, UTF-8) and libm.

## Risks

- long double is 80-bit on x86-64 but may be 64-bit (ARM, some ABIs);
  tests that depend on the extra digits would then fail. P07 replaces
  the number type behind one typedef.

## Open points

None.
