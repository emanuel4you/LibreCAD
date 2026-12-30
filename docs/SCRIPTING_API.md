# LibreCAD Scripting Manual & API Reference (LibreLisp & LibrePython)

LibreCAD provides an integrated **AutoLISP / Visual LISP interpreter (`LibreLisp`)**, an embedded **Python 3 module (`import librecad`)**, a native **DCL dialog engine**, and an **AutoCAD `.scr` macro runner**, all backed by the unified `RS_ScriptingApi` C++ layer.

> **Build Note (`developer` branch):** All scripting subsystems are guarded by `#ifdef DEVELOPER`. Make sure `-DDEVELOPER` is enabled in your CMake / qmake build configuration when compiling from source.

---

## 1. Architecture Overview

```text
+------------------+   +------------------+   +------------------+
|    LibreLisp     |   |   LibrePython    |   |   .scr Runner    |
| (AutoLISP / VL)  |   | (Python 3 SWIG)  |   |   (RS_Script)    |
+--------+---------+   +--------+---------+   +--------+---------+
         |                      |                      |
         +----------------------+----------------------+
                                |
                                v
                  +--------------------------+
                  |     RS_ScriptingApi      |
                  |  (Unified C++ Backend)   |
                  +-------------+------------+
                                |
                                v
                  +--------------------------+
                  | LibreCAD Document & GUI  |
                  +--------------------------+
```

---

## 2. Quick Start Examples

### 2.1 LibreLisp (`.lsp`)
Functions prefixed with `c:` (such as `c:demo`) are automatically registered as command-line aliases (`DEMO`).

```lisp
(defun c:demo (/ p1 p2)
  (setq p1 (getpoint "\nSpecify start point: "))
  (if p1
    (progn
      (setq p2 (polar p1 0.0 50.0))
      (command "_.LINE" p1 p2 "")
      (entmake (list '(0 . "CIRCLE")
                     (cons 10 p2)
                     '(40 . 12.5)
                     '(62 . 1))) ; ACI Color 1 = Red
      (princ "\nDone!")
    )
  )
  (princ)
)
```

### 2.2 LibrePython (`.py`)

```python
import librecad

core = librecad.RS_PythonCore()
gui = librecad.RS_PythonGui()

p1 = gui.getPoint("Specify start point: ")
if p1.valid:
    start = (p1.x, p1.y)
    end = core.polar(start, 0.0, 50.0)
    core.command(["_.LINE", start, end, ""])
    core.entmake([
        (0, "CIRCLE"),
        (10, end[0], end[1]),
        (40, 12.5),
        (62, 1),
    ])
```

### 2.3 AutoCAD Command Script (`.scr`)
Plain-text `.scr` files support `;` comments, `DELAY <ms>`, `RSCRIPT`, and `PAUSE` (`\`):

```text
; Draw a 100x50 rectangle and zoom extents
_.PLINE
0,0
100,0
100,50
0,50
C
_.ZOOM
E
```

Run via `(run-script "rect.scr")` / `(script "rect.scr")` in Lisp or `core.runScript("rect.scr")` in Python.

---

## 3. Core Concepts & Workflows

### 3.1 Sending CAD Commands (`command`)
Both engines translate AutoCAD-style command strings, prefixes (`_`, `.`), aliases (`PLINE`, `ERASE`, `RECTANG`, `ZOOM`, `PAN`, `HATCH`, etc.), 2D/3D points, `""` / `nil` / `None` (Enter), and `PAUSE` (`"\\"`) directly to the LibreCAD command line.

* **LibreLisp:**
  ```lisp
  (command "_.PLINE" '(0 0) '(100 0) '(100 50) "C")
  (command "_.LINE" '(0 0) PAUSE "") ; Waits for interactive user click
  ```
* **LibrePython:**
  ```python
  core.command(["_.PLINE", (0, 0), (100, 0), (100, 50), "C"])
  core.command(["_.LINE", (0, 0), "\\", ""])
  ```

### 3.2 DXF Entity Access (`entget`, `entmake`, `entmod`, `entdel`)
Entities are represented as association lists of DXF group codes:

* **Lisp:** Dotted pairs `'((0 . "LINE") (8 . "0") (10 0.0 0.0 0.0) (11 50.0 25.0 0.0))`
* **Python:** Lists of tuples `[(0, "LINE"), (8, "0"), (10, 0.0, 0.0, 0.0), (11, 50.0, 25.0, 0.0)]`

**Supported Entity Types:**
`POINT`, `LINE`, `CIRCLE`, `ARC`, `ELLIPSE`, `LWPOLYLINE` (including bulges `42`), `POLYLINE`, `SOLID`, `XLINE`, `SPLINE` (control points `10`, knots `40`, fit points `11`), `PARABOLA`, `HYPERBOLA`, `HATCH` (with boundary loops `91`–`93`), `WIPEOUT`, `IMAGE`, `TEXT`, `MTEXT`, `INSERT`, `LEADER`, `DIMENSION` (`Aligned`, `Rotated`, `Radial`, `Diametric`, `3PointAngular`, `Ordinate`), and `ARC_DIMENSION`.

#### Modifying an Existing Entity (`entmod`)

```python
en = core.entlast()
data = core.entget(en)
# Change ACI color (group code 62) to Green (3)
updated = [t if t[0] != 62 else (62, 3) for t in data]
if not any(t[0] == 62 for t in updated):
    updated.append((62, 3))
core.entmod(updated)
```

### 3.3 Extended Entity Data (`XData` & `regapp`)
Attach custom application metadata under DXF group code `-3`:

```python
core.regapp("MY_CAD_APP")
core.entmake([
    (0, "POINT"),
    (10, 10.0, 20.0, 0.0),
    (-3, [("MY_CAD_APP", [(1000, "Part-A42"), (1070, 105), (1040, 3.14)])])
])

# Read back filtered XData
ename = core.entlast()
edata = core.entget(ename, ["MY_CAD_APP"])
xdata = core.assoc(-3, edata)
```

### 3.4 Selection Sets (`ssget`, `ssadd`, `ssdel`, `ssname`, `sslength`)

* **Interactive selection:** `(ssget)` / `core.ssget()`
* **Select all entities:** `(ssget "A")` / `core.ssget("A")`
* **Filtered database selection (`"X"`):**

  ```lisp
  ;; Select all circles on layer "Walls"
  (setq ss (ssget "X" '((0 . "CIRCLE") (8 . "Walls"))))
  (if ss
    (princ (strcat "\nFound: " (itoa (sslength ss))))
  )
  ```

  ```python
  ss = core.ssget("X", [(0, "CIRCLE"), (8, "Walls")])
  if ss:
      for i in range(core.sslength(ss)):
          ename = core.ssname(ss, i)
          print(ename, core.entget(ename))
  ```

* **Additional Lisp modes:** `":S"` (single selection), `"L"` (last entity), `"P"` (previous).
* **Highlight in viewport:** `(sssetfirst nil ss)` / `core.sssetfirst(None, ss)`.

### 3.5 Symbol Tables & System Variables

* **Symbol Tables (`tblsearch`, `tblnext`):** Query `LAYER`, `BLOCK`, `LTYPE`, `STYLE`, `DIMSTYLE`, `UCS`, and `VIEW`.

  ```python
  layer = core.tblsearch("LAYER", "0")
  item = core.tblnext("LAYER", True)
  while item:
      print(core.assoc(2, item))
      item = core.tblnext("LAYER", False)
  ```

* **System Variables (`getvar`, `setvar`):** Read and modify drawing settings (`LTSCALE`, `CELTSCALE`, `TEXTSIZE`, `LIMMIN`, `LIMMAX`, `INSBASE`, `FILLMODE`, `SPLINESEGS`, `PLINEWID`, `FILLETRAD`, `CHAMFERA`, `CHAMFERB`, `PAPERSIZE`, `PAPERWIDTH`, `PAPERHEIGHT`, `PLOTSCALE`, `PLOTROTATION`, `DWGNAME`, `DWGPREFIX`, etc.).

### 3.6 DCL Dialogs (`load_dialog`, `new_dialog`, `start_dialog`)
LibreCAD compiles standard AutoCAD `.dcl` files directly into native Qt dialogs (`QDialog`, `QGroupBox`, `QListWidget`, `QSlider`, `QTabWidget`, `QPushButton`, etc.), supporting `@include "file.dcl"`, `+` string concatenation, `multiple_select = true`, and `client_data_tile` (`$data`).

```lisp
(setq dcl_id (load_dialog "my_dialog.dcl"))
(if (new_dialog "main_dlg" dcl_id)
  (progn
    (set_tile "title_edit" "Default Value")
    (action_tile "accept" "(setq val (get_tile \"title_edit\")) (done_dialog 1)")
    (action_tile "cancel" "(done_dialog 0)")
    (setq status (start_dialog))
    (unload_dialog dcl_id)
  )
)
```

### 3.7 Cross-Language Execution (Lisp <-> Python)

* **Call Python from LibreLisp:**
  * `(py-simple-string "print(2 + 2)")` / `(py-simple-file "script.py")`
  * `(py-eval-integer "len([1,2,3])")`, `(py-eval-float "3.14 * 2")`, `(py-eval-string "'hello'.upper()")`, `(py-eval-value "(10, 20, 30)")`
* **Call LibreLisp from LibrePython:**

  ```python
  lisp = librecad.RS_PythonLisp()
  res = lisp.EvalSimpleString("(+ 10 20 30)") # Returns "60"
  lisp.RunSimpleFile("macros.lsp")
  ```

---

## 4. LibreLisp Language & Built-in Reference

### Special Forms & Control Flow (22)
`and`, `def!`, `defmacro!`, `defun`, `do`, `fn*`, `foreach`, `if`, `lambda`, `let*`, `not`, `or`, `progn`, `quasiquote`, `quote`, `repeat`, `set`, `setq`, `trace`, `try*` (`catch*`), `untrace`, `while` — plus arbitrary `c[ad]+r` list accessors (`cadr`, `caddr`, `cdar`, etc.) and `cond`.

### Built-in Functions by Category

* **Entity & Database:** `entdel`, `entget`, `entlast`, `entmake`, `entmod`, `entnext`, `entsel`, `regapp`, `tblnext`, `tblsearch`, `get-patterns`, `snvalid`
* **Selection Sets:** `ssadd`, `ssdel`, `ssget`, `sslength`, `ssmemb`, `ssname`, `sssetfirst`
* **User Input & Commands:** `command`, `initget`, `prompt`, `getangle`, `getcorner`, `getdist`, `getint`, `getkword`, `getorient`, `getpoint`, `getreal`, `getstring`, `getvar`, `setvar`, `run-script`, `script`, `help`
* **Graphics & Display:** `grdraw`, `grtext`, `grvecs`
* **DCL & Standard Dialogs:** `acad_colordlg`, `acad_truecolordlg`, `action_tile`, `add_list`, `alert`, `client_data_tile`, `dimx_tile`, `dimy_tile`, `done_dialog`, `end_image`, `end_list`, `fill_image`, `get_attr`, `get_tile`, `getfiled`, `load_dialog`, `mode_tile`, `new_dialog`, `pix_image`, `set_tile`, `slide_image`, `start_dialog`, `start_image`, `start_list`, `term_dialog`, `text_image`, `unload_dialog`, `vector_image`
* **Geometry & Math:** `angle`, `distance`, `inters`, `polar`, `+`, `-`, `*`, `/`, `%`, `1+`, `1-`, `~ `, `abs`, `atan`, `cos`, `exp`, `expt`, `fix`, `float`, `gcd`, `log`, `log10`, `logand`, `max`, `min`, `rand`, `rand-int`, `rem`, `sin`, `sqrt`, `tan`
* **Strings & Conversion:** `ascii`, `atof`, `atoi`, `chr`, `itoa`, `pr-str`, `prin1`, `princ`, `print`, `println`, `prn`, `read-string`, `rtos`, `str`, `strcat`, `strcase`, `strlen`, `substr`, `terpri`, `vl-prin1-to-string`, `vl-princ-to-string`, `vl-string-left-trim`, `vl-string-right-trim`, `vl-string-search`, `vl-string-subst`, `vl-string-trim`, `wcmatch`
* **Lists, Vectors & Maps:** `append`, `apply`, `assoc`, `car`, `cdr`, `concat`, `conj`, `cons`, `contains?`, `count`, `dissoc`, `empty?`, `first`, `get`, `hash-map`, `keys`, `keyword`, `last`, `length`, `list`, `map`, `mapcar`, `member?`, `nth`, `rest`, `reverse`, `seq`, `subst`, `symbol`, `vals`, `vec`, `vector`, `vl-consp`, `vl-position`, `vl-remove`, `vl-remove-if`, `vl-remove-if-not`, `vl-sort`
* **Files & System:** `close`, `findfile`, `getenv`, `load`, `load-file`, `open`, `read-char`, `read-line`, `slurp`, `startapp`, `time-ms`, `timeout`, `vl-directory-files`, `vl-file-copy`, `vl-file-delete`, `vl-file-directory-p`, `vl-file-rename`, `vl-file-size`, `vl-file-systime`, `vl-filename-base`, `vl-filename-directory`, `vl-filename-extension`, `vl-filename-mktemp`, `vl-mkdir`, `write-char`, `write-line`
* **Predicates, Atoms & Meta:** `=`, `/=`, `<`, `<=`, `>`, `>=`, `atom`, `atom?`, `boolean?`, `bound?`, `boundp`, `deref`, `eval`, `exit`, `fn?`, `listp`, `macro?`, `meta`, `null`, `number?`, `numberp`, `reset!`, `swap!`, `throw`, `type`, `type?`, `with-meta`, `zero?`, `zerop`, `ver`, `copyright`, `credits`, `license`
* **Python Bridge:** `py-eval-float`, `py-eval-integer`, `py-eval-string`, `py-eval-value`, `py-simple-file`, `py-simple-string`

---

## 5. LibrePython Class & Method Reference (`import librecad`)

### `RS_PythonCore`

| Method | Description |
| :--- | :--- |
| `getDocument()`, `getContainer()`, `getGraphic()` | Access underlying LibreCAD C++ document/graphic pointers. |
| `command(args)` | Execute command string, point tuple, or argument sequence. |
| `runScript(path)` | Execute an AutoCAD `.scr` script file. |
| `entget(ename, apps=None)` | Return DXF tuple list for entity `ename` (optional XData `apps` filter). |
| `entmake(dxf_list)` | Create entity from DXF tuple list; returns created entity DXF list. |
| `entmod(dxf_list)` | Update existing entity (`-1` handle required); returns updated DXF list. |
| `entdel(ename)` | Delete entity by name; returns `ename` or `None`. |
| `entlast()` | Return entity name of last non-deleted entity. |
| `entnext(ename="")` | Return first entity name (if empty) or next entity after `ename`. |
| `entsel(prompt="")` | Prompt user to pick an entity; returns `(ename, (x, y, z))` or `None`. |
| `regapp(appName)` | Register an application name for XData (`1001`). |
| `ssget(mode=None, filter=None)` | Interactive selection (`None`), all (`"A"`), or filtered (`"X"`, DXF list). |
| `ssadd(ename="", ss="")` | Create a new selection set or add `ename` to `ss`. |
| `ssdel(ename, ss)` | Remove `ename` from selection set `ss`. |
| `ssname(ss, idx)` | Return entity name at 0-based index `idx` in `ss`. |
| `sslength(ss)` | Return number of entities in selection set `ss`. |
| `ssmemb(ename, ss)` | Return `ename` if present in `ss`, otherwise `None`. |
| `sssetfirst(grips, pickset)` | Highlight selection set `pickset` in the active viewport. |
| `tblsearch(tableName, symbolName, setNext=False)` | Search `LAYER`, `BLOCK`, `LTYPE`, `STYLE`, `DIMSTYLE`, `UCS`, `VIEW`. |
| `tblnext(tableName, rewind=False)` | Iterate entries in symbol table `tableName`. |
| `getPatternNames()` | Return list of available hatch pattern names. |
| `snvalid(symName, allowPipe=False)` | Validate symbol table identifier string. |
| `getvar(id)`, `setvar(id, val)` | Get or set CAD system variables. |
| `assoc(needle, dxf_list)` | Find first tuple starting with group code `needle`. |
| `angle(pnt1, pnt2)` | Return angle in radians between two 2D/3D points. |
| `distance(pnt1, pnt2)` | Return Euclidean distance between two 2D/3D points. |
| `polar(pnt, ang, dist)` | Return point offset from `pnt` by `ang` (radians) and `dist`. |
| `inters(pnt1, pnt2, pnt3, pnt4, onseg=True)` | Return intersection point of lines/segments `(p1,p2)` and `(p3,p4)`. |
| `grdraw(start, end, color, highlight=0)` | Draw temporary viewport vector line. |
| `grvecs(vlist, trans=None)` | Draw multiple temporary colored viewport vectors. |
| `grtext(flag, msg)` | Display temporary status/screen text. |

### `RS_PythonGui`

| Method | Description |
| :--- | :--- |
| `prompt(prompt)` | Print message to the scripting command line. |
| `initGet(str="", bit=0)` | Set input flags and allowed keywords for subsequent `get*` calls. |
| `getPoint(prompt="", basePoint=RS_Vector())` | Prompt user for a 2D/3D point (with optional rubber-band base point). |
| `getCorner(prompt="", basePoint=RS_Vector())` | Prompt user for opposite rectangle corner from `basePoint`. |
| `getDist(prompt="", basePoint=RS_Vector())` | Prompt user for a distance (`float`). |
| `getAngle(prompt="", basePoint=RS_Vector())` | Prompt user for an angle in radians (`float`). |
| `getOrient(prompt="", basePoint=RS_Vector())` | Prompt user for an orientation angle in radians (`float`). |
| `getInt(prompt="")` | Prompt user for an integer (`int`). |
| `getReal(prompt="")` | Prompt user for a floating-point number (`float`). |
| `getString(cr=False, prompt="")` | Prompt user for text (`cr=True` allows spaces). |
| `getKword(prompt="")` | Prompt user for a keyword defined via `initGet`. |
| `getFiled(title, def_name, ext, flags)` | Open native AutoCAD-style file selection dialog. |
| `acadColorDlg(color, by=True)` | Open ACI index color picker dialog. |
| `acadTrueColorDlg(color, allowbylayer=True, byColor=None)` | Open TrueColor / ACI dialog (`(52, idx)` / `(402, rgb)`). |
| `MessageBox(message)` | Show modal info message box. |
| `GetIntDialog(prompt)`, `GetDoubleDialog(prompt)`, `GetStringDialog(prompt)` | Show modal Qt input dialogs for int, float, or string. |
| `OpenFileDialog(title, filename, ext)` | Show modal Qt file picker dialog. |
| `readChar()` | Read a single character from input. |

### `RS_PythonDcl`

| Method | Description |
| :--- | :--- |
| `loadDialog(filename)`, `unloadDialog(id)` | Load or unload a `.dcl` file. |
| `newDialog(name, id)`, `startDialog()`, `doneDialog(res=-1)`, `termDialog()` | Initialize, display, close, or terminate a DCL dialog. |
| `setTile(key, val)`, `getTile(key)` | Set or read tile value. |
| `modeTile(key, mode)` | Enable, disable, focus, or hide a tile (`0`–`4`). |
| `actionTile(id, action)`, `clientDataTile(key, data)` | Bind Lisp callback expression and custom `$data` string to tile. |
| `getAttr(key, attr)` | Query DCL attribute value of a tile. |
| `startList(key, operation=-1, index=-1)`, `addList(val)`, `endList()` | Populate or modify `list_box` / `popup_list` items. |
| `dimxTile(key)`, `dimyTile(key)` | Get width and height of an `image` / `image_button` tile. |
| `startImage(key)`, `endImage()` | Begin or finish drawing commands on an image tile. |
| `fillImage(x, y, width, height, color)` | Fill rectangle on active image tile. |
| `vectorImage(x1, y1, x2, y2, color)` | Draw vector line on active image tile. |
| `pixImage(x1, y1, x2, y2, path)`, `slideImage(x1, y1, x2, y2, path)` | Render raster image or slide onto active image tile. |
| `textImage(x1, y1, x2, y2, text, color)` | Draw text onto active image tile. |

### `RS_PythonLisp`

| Method | Description |
| :--- | :--- |
| `RunSimpleString(cmd)` | Execute Lisp expression string; returns exit status (`0` on success). |
| `RunSimpleFile(filename)` | Load and execute a `.lsp` file; returns exit status (`0` on success). |
| `EvalSimpleString(cmd)` | Evaluate Lisp expression string and return result as string. |
| `EvalSimpleFile(filename)` | Load and evaluate a `.lsp` file and return result as string. |
