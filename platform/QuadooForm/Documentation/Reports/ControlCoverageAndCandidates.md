# QuadooForm control coverage and candidates

Investigation dated November 29, 2026. The current source registers **33 built-in component types**, of which **30 appear in the designer palette**. QuadooForm already covers most everyday form composition, including several substantial controls. The most attractive remaining additions are TrackBar, standalone ScrollBar, UpDown, FontDialog, and simple drawing controls. Splitter is a particularly useful next addition for application layouts, with more implementation work than those wrappers. ToolBar and RichEdit are important subsequent projects.

This assessment covers the native runtime, shared designer, Studio integration, and script adapters currently in the repository. A matching control name indicates functional overlap, not complete compatibility with every historical property or event. Effort ratings are engineering estimates from the existing architecture and Win32 APIs. This was a source and documentation investigation. No builds, behavioral tests, or XP VM tests were run.

## Comparison baseline

VB 6 includes both intrinsic controls and separately installed ActiveX controls. The comparison includes its shipped common controls, such as Slider and ToolBar, alongside its intrinsic controls. Edition and installation choices affected availability. Microsoft's original inventory survives in an archived copy of KB Q194784. [Microsoft VB 6 control inventory](https://library.thedatadungeon.com/msdn-2000-04/kbvb/Source/vbwin/q194784.content.htm)

The VCL baseline is the generation shipped with Delphi 6 and C++Builder 6. The original Borland guides establish period availability. Current Embarcadero references and Microsoft API documentation supply additional behavioral details. Later VCL additions are excluded from the historical gap count. [Borland Delphi 6 Developer's Guide, archived original](https://manualzz.com/doc/48930030/borland-6-delphi-developer%E2%80%99s-guide), [Borland C++Builder 6 Developer's Guide, archived original](https://manualzz.com/doc/31868587/borland-6-for-windows-c--builder-developer-s-guide)

The scope emphasizes controls useful in ordinary native desktop applications. Database binding, charts, embedded document servers, and communications components are considered separately because their integration involves larger subsystems.

## Current built-in inventory

The registry contains 25 visual or root types and eight nonvisual types. Form and Frame are document roots and runtime containers. They are excluded from the palette. MenuItem is a registered nonvisual type edited through the menu infrastructure, also excluded from the palette. Pointer is an additional designer tool. QuadooPlugin is supplied separately through Studio's package/runtime integration and is excluded from these built-in counts. [Registry.cpp](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Registry.cpp:168), [nonvisual registration](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Nonvisual.cpp:181), [menu registration](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/MenuModel.cpp:803), [palette filtering](D:/dev/projects/trunk/platform/QuadooForm/Designer/Editor.cpp:271)

| Area | Current QuadooForm types | VB 6 counterparts | VCL 6 counterparts | Current capability |
| --- | --- | --- | --- | --- |
| Roots | Form, Frame | Form, reusable UserControl in part | TForm, TFrame | Native form lifecycle, modal/nonmodal use, reusable runtime frames, client sizing, icon and keyboard support. |
| Containers | Panel, ScrollingPanel, GroupBox | PictureBox as a container, Frame | TPanel, TScrollBox, TGroupBox | Nested child controls, docking, anchors, padding, margins, constraints, and scrolling. |
| Pages | TabControl, TabPage | SSTab, TabStrip with application page management | TPageControl, TTabSheet | Real child pages, active-page selection, tab visibility, multiline tabs, cancellable page changes. |
| Text | Label, TextBox, Memo | Label, TextBox in single/multiline modes | TLabel, TEdit, TMemo | Windowless label, single-line password edit, multiline text with wrapping, read-only mode, scrollbars, and optional tab input. |
| Buttons and choices | Button, ImageButton, CheckBox, RadioButton | CommandButton, CheckBox, OptionButton | TButton, TBitBtn, TCheckBox, TRadioButton | Default/Cancel and modal results, image positioning, explicit disabled image or grayscale fallback, three-state checkboxes, sibling radio groups. |
| Text lists | ComboBox, ListBox | ComboBox, ListBox | TComboBox, TListBox | Ordered text items, selection, editable/noneditable combo styles, independent IRStringArray snapshots. |
| Hierarchical lists | TreeView | TreeView ActiveX | TTreeView | Lightweight stable node objects, hierarchy mutation, selection, images, checkboxes, expansion, label editing, and logical events. |
| Tabular/icon lists | ListView | ListView ActiveX | TListView | Four view modes, columns, subitems, item data, images, selection, checkboxes, editing, sorting callbacks, owner-data callbacks, and popup menus. |
| Progress and dates | ProgressBar, DateTimePicker, Calendar | ProgressBar, DTPicker, MonthView ActiveX | TProgressBar, TDateTimePicker, TMonthCalendar | Progress range/position/step, date/time formats and bounds, calendar selection and display options. |
| Drawing and images | Image, Canvas, ColorSwatch | Image, PictureBox drawing in part | TImage, TPaintBox in part | Embedded pictures, scaling and opacity, retained pixel drawing, text measurement, image-list drawing, and selectable/editable color swatches. |
| Status | StatusBar | StatusBar ActiveX | TStatusBar | Bottom docking on Form/Frame, one per root, panel text/width/icon, optional ImageList, size grip, and inspector/tree editing. |
| Dialog components | OpenFile, SaveFile, ColorDialog | CommonDialog operations | TOpenDialog, TSaveDialog, TColorDialog | File dialog properties and execution, embedded Quadoo color picker, accept/cancel events. |
| Shared images | ImageList | ImageList ActiveX | TImageList | Embedded image collections and editor, masking, DPI-scaled native HIMAGELIST snapshots, change notifications. |
| Timing | Timer | Timer | TTimer | Enabled, Interval, OnTimer, UI-thread delivery, design-mode suppression. |
| Menus | MainMenu, PopupMenu, MenuItem | Menu editor and PopupMenu operation | TMainMenu, TPopupMenu, TMenuItem | Hierarchy, separators, shortcuts, checked/enabled state, named events, real HMENU objects, simulated designer menu bar, and shared menu editor. |

The authoritative property and event definitions are in the implementation. Several earlier design/readme documents still describe smaller historical control sets. The primary sources for the table are [common metadata](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Metadata.cpp), [ListView metadata](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/ListMetadata.cpp), [TreeView](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/TreeView.cpp), [ImageButton](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/ImageButton.cpp), [StatusBar](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/StatusBar.cpp), [DateTimePicker](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/DateTimePicker.cpp), [Calendar](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Calendar.cpp), and [Canvas](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Canvas.cpp).

### Important differences within existing coverage

| Area | Difference that matters when planning additions |
| --- | --- |
| PictureBox | VB's PictureBox combines drawing and child containment. Image is windowless and Canvas is a drawing surface. Neither is a drop-in PictureBox container. Panel plus Image/Canvas covers many layouts. A unified drawing container would need its own behavior definition. |
| TabControl | QuadooForm's TabControl/TabPage pair corresponds most closely to a VCL page control. VCL's separate tab-only control is a different abstraction. |
| TextBox | Its specialized descriptors currently expose Text and Password. A VCL-style read-only single-line edit, maximum length, selection properties, and clipboard/undo methods would be useful incremental work. Memo already has ReadOnly. |
| ListBox and ComboBox | Current interfaces represent a single ItemIndex and plain text items. ListBox multi-selection, per-item data, sorted mode, custom drawing, and image items are separate additions. ComboBoxEx would address image items. |
| ImageButton | This supplies bitmap-button behavior, but there are no Down, GroupIndex, AllowAllUp, or Flat descriptors. It does not replace a grouped/toggle speed button. |
| Menus | MenuItem currently has no ImageIndex descriptor, and MainMenu/PopupMenu have no Images reference. Native menu images would be a separate ImageList consumer. |
| General control experience | Common metadata lacks Hint/ShowHint, a configurable TabStop, and a general family of mouse/double-click events. Canvas has its own mouse events. Filling these gaps may improve more forms than adding a specialized control. |

One existing adapter issue should be checked before expanding collection APIs. The `Panels` branch of `CComponentObject::GetIndexedProperty()` queries `IQuadooListView` and then checks whether the name is Items or Columns. That branch cannot implement `StatusBar.Panels[index]` correctly. This observation comes directly from the current source and was not retested here. [RuntimeObjects.cpp](D:/dev/projects/trunk/platform/QuadooForm/ScriptAdapter/RuntimeObjects.cpp:403)

## Best candidates with relatively small implementation scope

Small means a compact native wrapper or painter using existing metadata, lifecycle, serialization, and designer infrastructure. Medium means additional capture behavior, associated controls, collection objects, or specialized property editing. Every rating includes normal script/designer integration, a 20x20 palette icon, and focused tests. These are relative estimates, not delivery dates.

| Candidate | Historical counterpart | Value | Effort | Fit with QuadooForm |
| --- | --- | --- | --- | --- |
| TrackBar | VB Slider, VCL TTrackBar | High | Small after shared notification routing | Native trackbar, scalar/enum descriptors, no collection editor. Useful for volume, zoom, and other adjustable values. |
| ScrollBar with Orientation | VB HScrollBar/VScrollBar, VCL TScrollBar | High | Small after the same routing work | Native SCROLLBAR child. Adds independent value/viewport controls beyond a container's built-in scrolling. |
| UpDown | VB UpDown, VCL TUpDown | High | Small standalone, medium with Associate | Native spin buttons, numeric range and increment. An optional TextBox reference adds validation and lifetime coordination. |
| FontDialog | VB CommonDialog font operation, VCL TFontDialog | High | Small | Existing Font JSON and ChooseFontW inspector code provide a close starting point for a nonvisual component. |
| Bevel | VCL TBevel | Medium | Small | Windowless border/line painter using system colors and existing static-control infrastructure. |
| Shape and Line | VB Shape/Line, VCL TShape | Medium | Small | Windowless geometry, pen/fill properties, and DPI-aware drawing. Canvas supplies drawing primitives, but currently requires code to make persistent decorative elements. |
| HotKey | VCL THotKey | Medium | Small | Native HOTKEY_CLASS editor and a scalar shortcut value. Useful for shortcut preferences. |
| StaticText | VCL TStaticText | Low | Small | A native STATIC wrapper for applications that specifically need an HWND-backed label. Existing Label covers ordinary captions. |

The historical guides document the range, spin, graphical, and static controls above. Microsoft documents the native implementations and notification mechanisms. [Borland Delphi 6 guide](https://manualzz.com/doc/48930030/borland-6-delphi-developer%E2%80%99s-guide), [trackbars](https://learn.microsoft.com/en-us/windows/win32/controls/trackbar-controls), [scroll bars](https://learn.microsoft.com/en-us/windows/win32/controls/scroll-bars), [up-down controls](https://learn.microsoft.com/en-us/windows/win32/controls/up-down-controls), [hot-key controls](https://learn.microsoft.com/en-us/windows/win32/controls/hot-key-controls)

HotKey would edit a shortcut value. Registering an application or system-wide shortcut remains a separate operation. [Win32 hot-key editor and registration behavior](https://learn.microsoft.com/en-us/windows/win32/controls/hot-key-controls)

### Shared prerequisite for TrackBar and ScrollBar

`CContainer::Message()` forwards child WM_COMMAND and WM_NOTIFY through the child's public IQuadooMessageHandler capability. It currently has no corresponding child WM_HSCROLL/WM_VSCROLL forwarding. `CScrollingContainer::Message()` handles the container's own scrollbars only when LPARAM is zero. Preserve that distinction and forward nonzero-LPARAM notifications to the matching registered child, using IQuadooWinControl::GetHandle() and IQuadooMessageHandler. This can be an internal change using existing interfaces. Control-class names and concrete runtime pointers are unnecessary. [Windows.cpp](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Windows.cpp:817), [container scrolling](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Windows.cpp:949), [public message handler](D:/dev/projects/trunk/platform/QuadooForm/Published/QuadooForm.h:400)

A first TrackBar should offer Min, Max, Position, Orientation, Frequency, LineSize, PageSize, and tick placement, with logical OnChange and an optional tracking event. Read the current position using TBM_GETPOS and use separate range-limit messages to avoid packed 16-bit range assumptions. A ScrollBar should offer Min, Max, Position, SmallChange, LargeChange, and PageSize, with an explicit policy for the Win32 page-size adjustment to the effective maximum. Use SCROLLINFO for thumb tracking rather than taking the truncated position from HIWORD(WPARAM). [Win32 trackbar messages](https://learn.microsoft.com/en-us/windows/win32/controls/trackbar-controls), [Win32 scroll position APIs](https://learn.microsoft.com/en-us/windows/win32/controls/scroll-bars)

### UpDown and associated edits

Expose Min, Max, Position, Increment, Wrap, Orientation, and an optional Associate reference constrained to a suitable control in the same Form/Frame namespace. UDN_DELTAPOS provides a cancellable proposed change. Define one logical event sequence for native and programmatic changes and guard against duplicate edit/spin callbacks. Use the 32-bit range/position messages. A combined numeric edit can follow later.

Native buddy alignment can change an edit's bounds, and the current ComboBox/item infrastructure can recreate HWNDs. An association therefore needs destruction/recreation handling and an explicit layout policy. Merely retaining an HWND or enabling UDS_AUTOBUDDY is insufficient. [Win32 buddy behavior](https://learn.microsoft.com/en-us/windows/win32/controls/up-down-controls), [cancellable position notification](https://learn.microsoft.com/en-us/windows/win32/controls/udn-deltapos), [current item-control handle contract](D:/dev/projects/trunk/platform/QuadooForm/Published/QuadooForm.h:165)

### FontDialog

Use the existing nonvisual Execute/accept/cancel pattern and serialize a Font property with the existing QuadooProperty::Font representation. Reuse the inspector's conversion between font JSON and LOGFONTW. Commit the new value only after acceptance, distinguish cancellation from CommDlgExtendedError(), and decide whether effects such as underline/strikeout require an extension to the existing font schema. This is the clearest small addition for completing the common-dialog set. [current font picker](D:/dev/projects/trunk/platform/QuadooForm/Designer/Inspector.cpp:890), [current dialog component pattern](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Nonvisual.cpp:13), [Win32 font dialog](https://learn.microsoft.com/en-us/windows/win32/dlgbox/font-dialog-box)

## Useful additions with moderate scope

| Candidate | Historical counterpart | Suggested implementation and principal cost |
| --- | --- | --- |
| Splitter | VCL TSplitter | Resize an adjacent aligned sibling while preserving parentage. Reuse the layout/property APIs. Mouse capture, cancellation, constraints, DPI conversion, and live layout make this medium effort. |
| RadioGroup | VCL TRadioGroup | Items, ItemIndex, Columns, and OnChange over a group box with internally managed radio buttons. GroupBox plus RadioButton already handles the behavior manually. Collection-driven layout supplies the main convenience. |
| CheckListBox | VB ListBox checkbox style, VCL TCheckListBox | Maintain checked state independently from ItemIndex. A native list box needs checkbox painting, hit testing, Space handling, and measure/draw support. The existing ListView with CheckBoxes and hidden headers can already cover simple checklist screens. |
| SpeedButton | VCL TSpeedButton | Reuse image resources and button drawing. Add Down, GroupIndex, AllowAllUp, Flat, and group events. Matching VCL's windowless implementation also needs hover/capture routing. |
| ComboBoxEx | VB ImageCombo, VCL TComboBoxEx | Reuse native ImageList snapshots. Add lightweight item objects with text and image indexes, and handle the internal edit/combo HWNDs through existing keyboard capabilities. |
| HeaderControl | VCL THeaderControl | Native header with a Sections collection, widths, alignment, image indexes, click/resize/reorder events. Reuse the ListView column editor's concepts. Lower priority while report ListView covers most tabular displays. |
| ColorBox | VCL TColorBox | An owner-drawn color combo using Quadoo Color values and system-color names. ColorSwatch and ColorDialog already provide alternatives, so this adds a compact selection UI. |
| LabeledEdit | VCL TLabeledEdit | An edit and attached label as one designer unit. Define label placement, layout ownership, and whether it appears separately in the tree. Useful, but Label plus TextBox already covers it. |
| FindDialog and ReplaceDialog | VB CommonDialog operations, VCL TFindDialog/TReplaceDialog | Wrap the native modeless dialogs with retained FINDREPLACE buffers, registered-message routing, keyboard preprocessing, and deterministic teardown. More lifecycle work than FontDialog. |
| PrintDialog and PrinterSetupDialog | VB CommonDialog print operation, VCL TPrintDialog/TPrinterSetupDialog | Wrap the existing Win32 dialogs and own returned printer settings/DC resources explicitly. A useful printing API also needs a separate document-rendering contract. |
| File/drive/directory selectors | VB DriveListBox/DirListBox/FileListBox, VCL file-control family | Simple filesystem selectors can reuse ComboBox, ListBox, and TreeView plus Win32 enumeration. Shell namespace navigation, change tracking, and drive/network error behavior broaden the scope. |

The period Borland documentation establishes these VCL families, including ColorBox and LabeledEdit in C++Builder 6. VB 6's ListBox checkbox mode is also documented in Microsoft's migration comparison. The proposed implementations and effort ratings are specific to QuadooForm. [Borland C++Builder 6 guide](https://manualzz.com/doc/31868587/borland-6-for-windows-c--builder-developer-s-guide), [VB 6 inventory](https://library.thedatadungeon.com/msdn-2000-04/kbvb/Source/vbwin/q194784.content.htm), [Microsoft VB 6 control comparison](https://learn.microsoft.com/ja-jp/previous-versions/msdn/architecture-center/cc440027(v=vs.71)), [VCL checklist behavior](https://docwiki.embarcadero.com/Libraries/Sydney/en/Vcl.CheckLst.TCheckListBox), [Win32 modeless find/replace](https://learn.microsoft.com/en-us/windows/win32/dlgbox/find-and-replace-dialog-boxes)

### Splitter integration details

The existing AlignLeft/Right/Top/Bottom/Client and min/max constraints make Splitter a good architectural fit. The splitter should update the sibling's requested Width or Height in logical 96-DPI units and request layout. Respect creation/docking order, sibling visibility, minimum remaining space, and Escape/capture-loss cancellation. A native child window is a practical first implementation because existing windowless child dispatch primarily supports painting, hit testing, context menus, and button release, rather than a complete drag/capture system. [layout engine](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Layout.cpp), [windowless dispatch](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/Windows.cpp:897), [VCL splitter semantics](https://docwiki.embarcadero.com/Libraries/Athens/en/Vcl.ExtCtrls.TSplitter)

Studio already has a CSplitter implementation. It is an application window with its own layout contract, not a registered QuadooForm control. Its interaction code may be useful as a reference, but the new component should use QuadooForm's public property/layout behavior. [Studio splitter](D:/dev/projects/trunk/desktop/QuadooStudio/QuadooStudio/Splitter.h)

### MaskEdit needs a deliberate input contract

Both environments offered masked input. A restricted first version could be moderate work, but faithful mask behavior includes required/optional characters, literals, paste, selection replacement, undo, incomplete values, and Unicode input. ES_NUMBER alone does not implement it. Build the ordinary TextBox selection and editing surface first, then define a documented mask language and validation event. [VCL MaskEdit behavior](https://docwiki.embarcadero.com/Libraries/Sydney/en/Vcl.Mask.TMaskEdit), [VB 6 shipped masked edit](https://library.thedatadungeon.com/msdn-2000-04/kbvb/Source/vbwin/q194784.content.htm)

## Important controls that deserve larger passes

**ToolBar is the strongest larger addition.** ImageList and PopupMenu integration are already available. Use a native toolbar with a Buttons collection, stable item identities, image indexes, enabled/checked state, separators, dropdown menus, and click events. A full pass also needs command routing, tooltips, wrapping, DPI metrics, and designer editing. Full VCL behavior can host other controls, which introduces additional layout work. Menu and status-panel infrastructure provide patterns for named event-bearing entries and tree/inspector editing. Decide explicitly whether toolbar buttons participate in the component namespace or remain lightweight collection entries. [Win32 toolbar behavior](https://learn.microsoft.com/en-us/windows/win32/controls/toolbar-controls-overview), [VCL toolbar behavior](https://docwiki.embarcadero.com/Libraries/Sydney/en/Vcl.ComCtrls.TToolBar), [menu model](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/MenuModel.cpp), [status panel model](D:/dev/projects/trunk/platform/QuadooForm/QuadooForm/StatusPanels.cpp)

**RichEdit is the other major general-purpose gap.** The native control supplies the editing engine, but useful VB/VCL-style access needs plain text versus RTF persistence, selection, character/paragraph formatting, undo, streaming, and logical events. Select an XP-compatible Unicode Rich Edit class and keep its DLL loaded while windows exist. Riched20.dll supplies versions 2/3, while Msftedit.dll supplies 4.1. A basic wrapper is medium effort. A complete script-facing rich text API and designer RTF editor are a larger project. [Microsoft Rich Edit overview](https://learn.microsoft.com/en-us/windows/win32/controls/rich-edit-controls), [DLL and version mapping](https://learn.microsoft.com/en-us/windows/win32/controls/about-rich-edit-controls)

| Remaining family | Why it is a separate project |
| --- | --- |
| StringGrid, DrawGrid, ValueListEditor, VB FlexGrid | Windows supplies no general spreadsheet control. Editable cells, navigation, selection, scrolling, virtualization, and column/cell state need a new model. Existing ListView report/subitems already cover many read-mostly tables. |
| ActionList and command actions | Useful for sharing caption, checked/enabled state, shortcuts, and execution across menus/buttons/toolbars. This is a command architecture extending multiple controls. |
| CoolBar/rebar, ControlBar, PageScroller | Depend on useful child toolbars or hosted controls and add band ownership, wrapping, docking, or scrolling contracts. |
| Animate and MediaPlayer | AVI animation is a relatively small historical wrapper, but low priority for modern form utility. General media playback has a much broader resource and event model. |
| Database controls and data binding | Require datasets, navigation, validation, updates, and bindings beyond a visual wrapper. |
| Charting, OLE/ActiveX hosting, browser embedding | Require external engines or substantial host interfaces, deployment decisions, and additional compatibility work. |
| MDI application forms | Requires changes to form ownership, menu merging, activation, and application lifecycle. It is broader than adding a child control. |

A notification-area component would be useful in its own right, but should be planned from the application's lifetime policy and Shell_NotifyIcon behavior. Treat it as an additional feature beyond this historical palette comparison. A folder-picker component is another useful extension, although VCL 6's SelectDirectory helper is a different API from later folder-dialog components. [SelectDirectory helper](https://docwiki.embarcadero.com/CodeExamples/Sydney/en/SelectDirectory_%28Delphi%29)

## Implementation principles for the next additions

1. **Preserve the factory model.** Add a per-type factory, property/event descriptors, and an actual capability implementation. Independent external implementations must remain supported through published interfaces. The runtime DLL stays independent of QuadooScript. [published factory contract](D:/dev/projects/trunk/platform/QuadooForm/Published/QuadooForm.h:421)
2. **Use generic message routing.** Extend notification forwarding by HWND and queried capabilities. TrackBar, ScrollBar, HotKey, and UpDown should not introduce type-name tests in the keyboard or container code. Review WM_MEASUREITEM forwarding if native owner-drawn list/combo controls are added.
3. **Reuse existing value representations.** Text item snapshots should use IRStringArray. Embedded pictures, Quadoo Color, Font, object references, and native ImageList snapshots already have contracts. Retain an ImageList snapshot while a native control uses its borrowed HIMAGELIST, and respond to rebuild/destruction notifications. [item and image-list contracts](D:/dev/projects/trunk/platform/QuadooForm/Published/QuadooForm.h:165), [native image-list lifetime](D:/dev/projects/trunk/platform/QuadooForm/Published/QuadooForm.h:789)
4. **Keep persisted geometry at 96 DPI.** Scale control bounds, tick/handle metrics, image sizes, section widths, and decoration widths where appropriate. Numeric positions and increments are application values and should not scale with DPI.
5. **Define event semantics before writing handlers.** Construction/deserialization should be silent where existing controls are silent. Define when programmatic changes raise events, avoid duplicates from Win32 notifications, and handle cancellation, reentrant edits, and destruction inside callbacks.
6. **Integrate once through the shared designer.** Scalar descriptors normally receive property editing automatically. Collections may require editors or outline adapters. Supply the 20x20 artwork and runtime resource through IQuadooPaletteIcon so Studio and the standalone designer discover the control uniformly.
7. **Add script behavior at the existing adapter layer.** Ordinary descriptor properties already pass through CComponentObject. New methods and collection objects need explicit bindings. External components can provide IQuadooObject, which the adapter forwards to, but that handler assumes responsibility for the forwarded operations. Prefer additive optional native interfaces for new capabilities. [script adapter](D:/dev/projects/trunk/platform/QuadooForm/ScriptAdapter/RuntimeObjects.cpp:238)
8. **Keep the existing compatibility and test conventions.** Use VS2008, no STL/exceptions, XP-era APIs and fallback styles, and Win32/x64-safe handles. Current Microsoft API pages sometimes state a newer supported Windows baseline, so confirm individual messages against the installed SDK and test XP behavior. Add tests under tests, write results under tests/results, and validate Debug/Release, JSON, DPI, rollback, events, and native-resource cleanup.

## Recommended order

| Pass | Scope | Reason |
| --- | --- | --- |
| 1 | Generic child scroll notifications and TrackBar | Small useful control that establishes the shared routing needed by the remaining range controls. |
| 2 | ScrollBar, then UpDown | Completes the basic range-input family and reuses that routing. Add Associate support with explicit lifetime/layout rules. |
| 3 | FontDialog and Bevel/Shape/Line | Small additions that complete common form decoration and font selection. These can be implemented independently of the range controls. |
| 4 | Splitter and common Hint/ShowHint support | High everyday value for application layouts and discoverability. |
| 5 | RadioGroup and CheckListBox, plus TextBox/ListBox API improvements | Reduces repetitive application code and closes practical differences in existing coverage. |
| 6 | ToolBar | Reuses menus, images, layout, and the hint infrastructure, with a dedicated collection/design pass. |
| 7 | RichEdit, then MaskEdit or grids according to application demand | Larger data/editing contracts benefit from a focused scope and the preceding edit API work. |

The recommended next control is **TrackBar**, including generic child scroll-message forwarding. FontDialog and simple painted decorations are also small independent tasks. Splitter is the strongest layout addition, while ToolBar is the most consequential larger remaining control. Before implementation, settle numeric event/clamping semantics, the UpDown association policy, and the toolbar button identity model in the relevant control plans.
