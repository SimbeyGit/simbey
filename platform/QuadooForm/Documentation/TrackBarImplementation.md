# TrackBar and StatusBar.Panels

Implemented November 29, 2026. TrackBar is a native `msctls_trackbar32` wrapper
registered through the existing factory catalog. Its descriptors supply property
editing, JSON persistence, script access, and palette discovery to both designer
hosts. No interface, vtable, export, or script-compiler change was required.
The new 20x20 TrackBar.ico is a standard DLL resource; TrackBar.png and
Icons/GenerateTrackBarIcon.ps1 supply the artwork and its reproducible source.

## Properties and events

| Property | Default | Behavior |
| --- | --- | --- |
| Min / Max | 0 / 10 | Inclusive signed integer range; Min must not exceed Max. |
| Position | 0 | Clamped to the range, including when either endpoint changes. |
| Frequency | 1 | Distance between automatic tick marks. |
| LineSize / PageSize | 1 / 2 | Positive native keyboard/scroll increments. |
| Orientation | Horizontal | Horizontal or Vertical. |
| TickMarks | BottomRight | BottomRight, TopLeft, or Both. |
| TickStyle | Auto | Auto or None. |

The usual window-control properties, layout, tab order, keyboard/focus events,
and PopupMenu reference remain available. The default dimensions are 150 x 45
logical pixels. Window geometry and the fixed 16-pixel thumb scale with DPI;
range values, increments, and tick frequency remain logical values and are never
DPI-scaled or rewritten by layout. Orientation does not exchange Width/Height.

`OnChange` fires once when the logical position changes, whether from a property
assignment, range clamping, mouse input, or keyboard input. Assigning the same
effective position returns S_FALSE without an event. `OnTracking` reports native
TB_THUMBTRACK notifications after OnChange. Both expose a read-only integer
`Position` argument. Construction and design-mode edits invoke no application
callbacks. Native notifications read TBM_GETPOS instead of the truncated upper
word of the scroll message. Reentrant changes supersede an obsolete position;
destruction in OnChange prevents subsequent OnTracking dispatch.

The native signed range span is limited to INT_MAX. Automatic ticks are limited
to 65,535 intervals to avoid unbounded native allocation. Increase Frequency or
select TickStyle=None before widening a range past that tick limit. Invalid
changes return E_INVALIDARG before publishing properties; invalid definitions
fail construction transactionally. Manually positioned ticks and range-selection
highlighting are outside this implementation.

```json
{
  "type": "TrackBar",
  "name": "Volume",
  "properties": {
    "Min": 0,
    "Max": 100,
    "Position": 50,
    "Frequency": 10,
    "PageSize": 10
  },
  "events": { "OnChange": "VolumeChanged" }
}
```

## Shared native routing

CContainer::Message forwards child WM_HSCROLL/WM_VSCROLL by the HWND in lParam,
using IQuadooWinControl::GetHandle and IQuadooMessageHandler. It honors handled
and LRESULT without checking a window class, type name, or private interface.
Zero-lParam messages continue to control a scrolling container's own bars.
Unhandled child scroll notifications do not enter the color-paint fallback.
The routing regression includes an independent public-interface control using a
STATIC window, as well as TrackBars in ordinary and scrolling containers.

## StatusBar.Panels correction

CComponentObject::GetIndexedProperty had a Panels-specific block that queried
IQuadooListView and then rejected any property other than Items or Columns.
Removing that block restores the existing generic collection-adapter path.
Native IQuadooObject forwarding still takes precedence. The regression compiles
script that uses both Status.Panels[index] and a retained Panels collection,
edits panels, inserts/deletes/reorders entries, and rejects invalid indexes.
Retained adapters return EDestroyed after the form is destroyed.

## Focused validation

After building the affected Win32 projects with VS2008, run:

```powershell
tests\platform\QuadooForm\test-trackbar.ps1 -Configuration All
tests\platform\QuadooForm\test-trackbar.ps1 -Configuration All -Platform x64
```

This runner executes only the new native TrackBar, shared designer, Studio,
script adapter, and StatusBar.Panels adapter cases. Output goes to
tests/results/TrackBarLogs; Studio fixtures go to tests/results/scratch. When
available, QuadooListViewTestDesktop.exe runs native windows on an isolated
desktop without switching the user's desktop. Expected invalid-input checks
can print HRESULT traces in Debug builds without failing the tests.

The tests cover 96/144/192-DPI layout, full 32-bit positions, event reentrancy and
destruction, native style replacement, COM identity, JSON round trips, palette
artwork, generated Studio control members, and project save/reopen. Manual
mouse/visual inspection and execution on an actual Windows XP VM remain separate
checks; the implementation uses XP-era common-control messages and VC9 syntax.

Native message behavior follows the Microsoft
[trackbar documentation](https://learn.microsoft.com/en-us/windows/win32/controls/trackbar-controls).
TBM_SETTICFREQ is used only while TBS_AUTOTICKS is enabled.

## Results

VS2008 Debug and Release builds passed for Win32 and x64, including QuadooForm,
the shared designer library, standalone designer, Quadoo Studio, AQVMT, AQVMDbg,
and the affected test projects. Existing deprecated wsprintf warnings and the
existing x64 QVMWindows.cpp LRESULT-to-INT warning remain; the new TrackBar and
panel-adapter tests introduced no compiler warnings. SimbeyCore, JSON, and the
QuadooScript compiler/VM dependency DLLs were not rebuilt.

The final focused run passed in all four configurations:

| Test | Assertions in each configuration |
| --- | ---: |
| Native TrackBar and generic scroll routing | 107 |
| Shared designer TrackBar | 12 |
| Studio TrackBar integration | 4 |
| Script TrackBar adapter | 4 |
| StatusBar.Panels adapter | 7 |
| Total | 134 |

Only these focused cases were executed. Windows XP VM execution and manual
visual/mouse testing were not performed.
