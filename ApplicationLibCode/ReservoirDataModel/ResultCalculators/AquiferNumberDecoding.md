# Decoding AQUIFERN into riAQUIFERN

`AQUIFERN` is a static integer array written to the INIT file by OPM Flow. It stores aquifer
membership as a **bitmask**, which is hard to read when a model has many aquifers. ResInsight
decodes it into the derived static result `riAQUIFERN`
(see `RigAquiferNumberResultCalculator`).

## Encoding written by OPM Flow

Source: `opm-common`, `opm/output/eclipse/WriteInit.cpp` (`writeNumericalAquifers`).

`AQUIFERN` is an `int32` per active cell, initialised to `0`. For aquifer id `n` (1-based):

| Cell type                                          | Keyword  | Value written            |
|----------------------------------------------------|----------|--------------------------|
| Numerical aquifer cell itself                      | AQUNUM   | `-(1 << (n - 1))`        |
| Cell connected to aquifer `n`                      | AQUANCON | `+= 1 << (n - 1)`        |
| Cell without any aquifer                           | -        | `0`                      |

A cell connected to several aquifers gets the sum of the individual bit values, so each aquifer
number is one bit in the value. Because the array is `int32`, at most 31 aquifers can be encoded.

Examples:

| AQUIFERN | Meaning                                  |
|----------|------------------------------------------|
| `0`      | No aquifer                               |
| `1`      | Connected to aquifer 1                   |
| `4`      | Connected to aquifer 3                   |
| `16384`  | Connected to aquifer 15                  |
| `5`      | Connected to aquifers 1 and 3            |
| `-2`     | Numerical aquifer cell of aquifer 2      |

## Decoding

For each active cell, with `v = AQUIFERN`:

1. `v == 0`: no aquifer. `riAQUIFERN` is `0`.
2. `m = |v|`. The set bits of `m` are the aquifer numbers: bit index `i` (0-based) is aquifer `i + 1`.
3. `riAQUIFERN` is the **lowest** aquifer number, `countr_zero(m) + 1`, with the sign of `v`: positive
   for cells connected to an aquifer, negative for numerical aquifer cells.
4. The aquifer count is the number of set bits, `popcount(m)`. A value greater than 1 identifies
   cells with multiple aquifer connections, where `riAQUIFERN` alone is ambiguous. The count is
   returned by `RigAquiferNumberResultCalculator::decode()`, but is not available as a result.

Values that are not integers, or that fall outside the `int32` range, are treated as `0` (no
aquifer). Non-finite (undefined) values leave the result undefined (`inf`).

For single-aquifer cells the mapping is one-to-one, so `riAQUIFERN` has the same number of unique
values as `AQUIFERN`: `-2147483648 -> -32`, `-64 -> -7`, `-1 -> -1`, `0 -> 0`, `1 -> 1`,
`64 -> 7`, `1073741824 -> 31`, and so on.

## Display

`riAQUIFERN` is a category result, so it is shown with the standard category legend: one legend
entry per unique value.

## Open points

- How cells with multiple connections should be presented is not decided. The current choice is
  lowest aquifer number. The aquifer count is decoded, but not shown.
