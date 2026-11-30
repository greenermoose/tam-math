# P07: Bignum engine (PH07)

- **Status:** not started
- **Goal:** our own decimal arbitrary-precision numbers, with no GMP or
  MPFR, for exact-looking results in scientific mode.

## Versions

- **0.2.0** Decimal arbitrary precision for + − × ÷, powers and roots;
  the transcendental functions by series to the chosen precision.
- **0.2.1** Short exact fractions shown beside decimals.

## Acceptance

- The engine tests pass with both number types; 0.1 + 0.2 = 0.3 exactly;
  2^200 prints every digit.

## Dependencies

None added.

## Risks

- Speed: graphing keeps long double.

## Open points

- Fred decided long double first (2026-11-30); the precision target is
  open.
