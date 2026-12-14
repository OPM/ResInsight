# Derived Eclipse Results

Results computed by ResInsight, as opposed to results read from file, are implemented as calculators in
`ApplicationLibCode/ReservoirDataModel/ResultCalculators/`. A calculator registers itself, so adding a derived result
means adding one calculator file pair. No changes are needed in `RigCaseCellResultsData`.

## How it works

- `RigEclipseResultCalculator` is the base class. Calculators are stateless, and one instance is shared by all cases.
  The results data they operate on is passed to each call.
- `RigEclipseResultCalculatorRegistry` holds the calculators, ordered by registration name.
- `RigCaseCellResultsData::createPlaceholderResultEntries()` asks each calculator for the results it provides for
  the case, and creates the missing entries. The entries are flagged with `mustBeCalculated`.
- When a flagged result is requested, the calculator matching the address is found. The dependencies are loaded,
  and `calculate()` is called if the result has no values.
- A result that exists on file gets its entry from the reader, without the flag, and is never computed.

## Adding a derived result

1. Create `RigMyResultCalculator.h` and `RigMyResultCalculator.cpp` in `ResultCalculators/`, with a class derived
   from `RigEclipseResultCalculator`.
2. Add the `.cpp` file to `ResultCalculators/CMakeLists_files.cmake`.
3. Register the calculator in the `.cpp` file. The name must be unique, use the class name:

   ```cpp
   static RigEclipseResultCalculatorRegistrar<RigMyResultCalculator> s_myResultRegistrar( "RigMyResultCalculator" );
   ```

4. Implement the virtual functions:

   | Function | Purpose |
   |----------|---------|
   | `providedResults()` | The result addresses to create entries for in this case. Return nothing when the inputs are missing or a feature is disabled. |
   | `isMatching()` | True for the addresses computed by the calculator. |
   | `dependencies()` | The inputs to load before `calculate()`. The calculation is skipped if a required input has no values. |
   | `scope()` | How the values are organized, see below. The default is `STATIC`. |
   | `calculate()` | Computes the values. |
   | `progressTitle()` | Optional. Shows progress when the result is computed for all time steps. |

5. Add a test, see `ApplicationLibCode/UnitTests/RigResultCalculatorValues-Test.cpp`.

`RigCellVolumeResultCalculator` is a small example of a static result, and `RigSgasResultCalculator` of a result
computed for one time step at a time.

## Scope

| Scope | Values | `calculate()` is called |
|-------|--------|-------------------------|
| `STATIC` | One set of values | Once, with time step index 0 |
| `ALL_TIME_STEPS` | One set of values per time step | Once, and computes all time steps |
| `SINGLE_TIME_STEP` | One set of values per time step | Once for each time step without values |

Use `SINGLE_TIME_STEP` when a time step can be computed from the inputs for the same time step. The inputs are then
loaded for one time step only when one time step is requested, which limits the memory usage for statistics and grid
calculations.

## Accessing values

The calculators are not friends of `RigCaseCellResultsData`. Use the protected functions of the base class:

- `ensureOutputEntries()` finds or creates the entries of the results computed by the calculator.
- `outputValues()` and `outputTimeSteps()` return the values to write to.
- `inputValues()` returns the values of an input, or `nullptr` if the input has no values.

Creating an entry can move the values of all results. Call `ensureOutputEntries()` for all outputs before taking
references to input or output values.

## Things to be aware of

- A result with values is not recomputed. When a result is recomputed, the results depending on it, as given by
  `dependencies()`, are cleared and recomputed on next use. This is not done for results with scope
  `SINGLE_TIME_STEP`, as a time step is recomputed from unchanged inputs.
- The order of the result entries follows the registration names. Do not rely on the result index.
- The values for non-neighbor connections (riTRANXYZ, riMULTXYZ, riTRANXYZbyArea and the Allan results) are written
  directly to `RigNNCData`, and are not covered by the checks above. See the TODO in `RigEclipseResultCalculator.h`.
- A result is only cleared when one of its `dependencies()` is recomputed. If the values depend on something else,
  the code changing it must clear the result. The faults of the grid are an example, see
  `RigTransmissibilityCalcTools::clearResultsComputedFromFaults()`. The active formation names are another, see
  `RigCaseCellResultsData::setActiveFormationNames()`.
- Tests opening an Eclipse case must set the grid reader and the reader settings explicitly, as the default values
  are taken from the preferences of the user. See `openModelForValues()` in `RigResultCalculatorValues-Test.cpp`.
