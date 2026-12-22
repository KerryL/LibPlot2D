# Plot model plan

Covers items 12 (pass-through and coupling), 13 (the grid is the data model) and 14 (drawing changes state) from the December 2026 review. Based on `master` at `a1b090e`.

## Status

Steps 1, 2, 3, 4 and 6 are done (December 2026). Steps 5 and 7 are not started. "Where things are now" describes the code before step 1.

Differences from the plan:

- `make test` has not been run on Linux yet. All checks so far were on Windows.
- `PlotModel` includes `renderer/color.h`, because `Color` is a plain value class and other programs include it from there.
- `PlotObject` gets data from its `PlotCurve` objects, which refer to the data in the model, so it doesn't need the model.
- The model also holds the X label. The other labels move in step 5.

## Goal

One object, `PlotModel`, holds everything that describes a plot: curves, names, styles, labels and axis ranges. The renderer and the grid both display the model, and neither one needs the other.

This is a design change. Plots should look the same and draw at the same speed when it is finished.

## Where things are now

| Information | Where it lives today |
|---|---|
| Curve data | `GuiInterface::mPlotList` (owner), `PlotObject::mDataList` (pointers), `PlotCurve::mData` (reference) |
| Curve style (color, visibility, line size, marker size, axis) | Grid cells, copied to `PlotCurve` |
| Curve name | Grid cells only |
| X label for time data | `GuiInterface::mGenericXAxisLabel` and grid cell (0, Name) |
| Axis ranges, auto-scaling | `PlotObject`, copied to each `Axis`, then rounded by `Axis::DrawTickLabels()` while drawing |

Problems this causes:

- `GuiInterface` reads grid cells in 33 places. Curve index and grid row differ by one, and the conversion is done by hand each time.
- Without a grid there is nowhere to store names or styles. TransferFunctionPlotter works this way, so it has no legend entries and sets styles directly on the renderer.
- `CurveIsVisible()`, `CurveIsOnRightAxis()` and `HideAllCurves()` use the grid without checking for it, so they would crash in a program that has no grid.
- 41 of the 143 `PlotRenderer` methods only forward to `PlotObject`.

## Target design

```
              PlotModel  (curves, names, styles, labels, axis ranges)
              /       \
     observes           observes
   PlotRenderer        PlotListGrid
              \       /
             GuiInterface  (thin API used by programs)
              /       \
        FileLoader   CurveOperations
```

```cpp
struct CurveStyle
{
	Color color;
	double lineSize = 1.0;
	int markerSize = -1;	// Same meaning as today: negative is automatic
	bool visible = true;
	bool rightAxis = false;
};

class PlotModel
{
public:
	class Observer
	{
	public:
		virtual ~Observer() = default;
		virtual void CurveAdded(const unsigned int& index) = 0;
		virtual void CurveRemoved(const unsigned int& index) = 0;
		virtual void CurveChanged(const unsigned int& index) = 0;
		virtual void AxesChanged() = 0;
		virtual void UpdateFinished() = 0;	// Repaint here, once per batch
	};
	// Curve access, style and name setters, BeginUpdate()/EndUpdate(), ...
};
```

Rules:

- The model includes no renderer, grid or window headers, so it can be tested without a window.
- Curves are identified by index, as today. Only the grid knows that row = index + 1.
- `GuiInterface::ScopedUpdate` keeps working and starts and ends a model update.
- The model owns the curve data. Observers must release their references in `CurveRemoved()`, which is called before the data is deleted.

## Steps

Each step gets its own branch, leaves the library working, and can be merged by itself. You can stop after any of them.

### Step 1: Put tests in the repository (medium)

The tests used so far are temporary scripts outside the repository.

- Add a `test` folder with one small program, a Visual Studio project and a `make test` target. Use no test framework, to avoid a new dependency.
- **Without a window:** expression parsing, dataset math, file loading (ASCII, UTF-8, UTF-8 with a marker, Latin-1).
- **With a window:** curve position against gridlines, sharp gridlines, last label inside the window, add/remove/hide curves, legend contents, a program with no grid.
- Tests must never wait for a dialog.

**Done when:** the tests pass on Windows, and on Linux. This would also be the first Linux run of the recent changes.

### Step 2: Add the model and move styles and names into it (large)

- Add `PlotModel` and `CurveStyle` in a new `src/model` folder. Add the folder to `DIRS` in `makefile` and to the Visual Studio project.
- `GuiInterface` owns the model. Replace the cell reads for color, sizes, visibility, axis and name with model reads.
- Grid edits update the model, then the model updates the renderer. The grid only displays values.
- Move `GetNextColor()` out of `PlotListGrid`, so curves get colors with or without a grid.

**Done when:** `GuiInterface` reads no grid cells, and the three methods listed above work without a grid.

**Watch for:** the legend is off by default and must stay that way. In TransferFunctionPlotter, turning it on currently shows an empty legend; after this step it will list the curves. `PlotRenderer::SetCurveProperties()` must also update the model, since TransferFunctionPlotter calls it directly.

### Step 3: Make the renderer and grid observers (medium)

- `PlotRenderer` and `PlotListGrid` implement `PlotModel::Observer`.
- Remove the friend access to `GuiInterface`, and the direct calls it makes to keep the grid and renderer matched.
- Cursor values: `PlotObject` reports them through an event instead of calling `GuiInterface`. This is its only call to `GuiInterface`, so the reference can then be deleted.

**Done when:** `PlotObject` does not mention `GuiInterface`, and one batch of changes still causes one repaint.

### Step 4: Use one curve list (small)

- The model owns the data. Delete `PlotObject::mDataList` and use the model's list, with one `PlotCurve` for each model curve.
- Give `ExpressionTree` the model's list. Its constructor takes a `ManagedList` pointer and FugeDynamics uses it, so keep that constructor.

**Done when:** adding or removing a curve changes one list, plus the drawing objects that follow it.

### Step 5: Move axis ranges into the model (large, highest risk)

- Move ranges, auto-scale settings, labels and logarithmic flags from `PlotObject` to the model.
- Move range rounding out of `Axis::DrawTickLabels()` into a layout function that runs before drawing (item 14).
- Move auto-scaling and tick spacing into functions that take numbers and return numbers, and test them without a window.

**Done when:** drawing the same plot twice changes nothing in the model, and curve and label positions match the results from before the step.

**Watch for:** this is the code that decides whether a plot can be misread. Compare images before and after on both graphics cards, for linear, logarithmic, equal-scaled and Unix-time plots.

### Step 6: Split up GuiInterface (medium)

- `FileLoader`: `LoadFiles()`, `LoadText()`, `ReloadData()`, export and file types.
- `CurveOperations`: derivative, integral, RMS, FFT, FRF, filter, fit, wrap, scale and shift. Work on datasets only.
- `GuiInterface` keeps its current public methods and hands the work over. Dialogs stay with it.

**Done when:** the operations are tested without a window.

### Step 7: Remove the forwarding methods (small)

- Give programs access to the model, and remove `PlotRenderer` methods that only forward.
- Keep `SetMajorGridOn()`, `SetCurveProperties()` and `SetXLogarithmic()`, the only three that DataPlotter, FugeDynamics and TransferFunctionPlotter call.

**Done when:** all three programs compile without changes.

## Effect on other programs

| Program | Uses | Expected change |
|---|---|---|
| DataPlotter | Renderer and grid | None |
| FugeDynamics | Renderer, grid, `ExpressionTree`, filters | None |
| TransferFunctionPlotter | Four renderers, no grid | None |
| warp_screen, WarpBlend_old | `RenderWindow` and `Primitive` only | None; these classes are not touched |

All of them need a full rebuild after each step, because class sizes change.

## Checks after every step

- All tests pass, including a build with assertions turned on.
- Panning 40 curves of 100,000 points stays near 15 ms per frame, and adding them stays near 415 ms (RTX 4070).
- DataPlotter, FugeDynamics and TransferFunctionPlotter build, start and close.
- The Linux build succeeds.

## Good places to stop

- **After step 1:** tests protect the library, whatever happens next.
- **After step 4:** item 13 is mostly fixed: the grid is no longer the data model and the curve lists are merged. This is the best value for the effort.
- **After step 7:** items 12, 13 and 14 are finished.

## Decision to make

How far to go. Recommended: steps 1 to 4, then decide about the rest.
