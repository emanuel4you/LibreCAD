# LibreCAD Scripting API Reference (LibreLisp & LibrePython)

LibreCAD provides an integrated **AutoLISP / Visual LISP engine (`LibreLisp`)** and an embedded **Python 3 bridge (`import librecad`)** backed by the unified `RS_ScriptingApi` layer.

---

## 1. Key Capabilities

* **Full DXF Entity Access (`entget`, `entmake`, `entmod`, `entdel`, `entlast`, `entnext`, `entsel`):**
  * Supports `POINT`, `LINE`, `CIRCLE`, `ARC`, `ELLIPSE`, `LWPOLYLINE` (including bulges `42`), `POLYLINE`, `SOLID`, `XLINE`, `SPLINE` (control points `10`, knots `40`, fit points `11`), `PARABOLA`, `HYPERBOLA`, `HATCH` (with boundary loops `91`–`93`), `WIPEOUT`, `IMAGE`, `TEXT`, `MTEXT`, `INSERT`, `LEADER`, `DIMENSION` (`Aligned`, `Rotated`, `Radial`, `Diametric`, `3PointAngular`, `Ordinate`), and `ARC_DIMENSION`.
* **Extended Entity Data / XData (`regapp` & DXF Group Code `-3`):**
  * Register application IDs via `(regapp "APPID")` / `core.regapp("APPID")`, attach XData in `entmake` / `entmod`, and filter XData in `(entget ename '("APPID"))` / `core.entget(ename, ["APPID"])`.
* **AutoCAD Command & `.scr` Script Execution:**
  * `(command "_.LINE" '(0 0) '(100 50) "")` and `core.command(["_.LINE", (0, 0), (100, 50), ""])` automatically translate AutoCAD prefixes (`_`, `.`), command aliases (`PLINE`, `ERASE`, `RECTANG`, `ZOOM`, `PAN`, `HATCH`, etc.), 2D/3D points, `""`/`nil` (Enter), and `PAUSE` (`"\\"`).
  * `(run-script "file.scr")` / `core.runScript("file.scr")` execute standard AutoCAD `.scr` macro files including `;` comments, `DELAY`, `RSCRIPT`, and `PAUSE`.
* **Symbol Tables, Hatch Patterns & System Variables:**
  * `tblsearch` and `tblnext` support `LAYER`, `BLOCK`, `LTYPE`, `STYLE`, `DIMSTYLE`, `UCS`, and `VIEW`.
  * `(get-patterns)` / `core.getPatternNames()` list all installed hatch patterns.
  * `getvar` / `setvar` expose drawing, dimension, and plot settings (`LTSCALE`, `CELTSCALE`, `TEXTSIZE`, `LIMMIN`, `LIMMAX`, `INSBASE`, `FILLMODE`, `SPLINESEGS`, `PLINEWID`, `FILLETRAD`, `CHAMFERA`, `CHAMFERB`, `PAPERSIZE`, `PAPERWIDTH`, `PAPERHEIGHT`, `PLOTSCALE`, `PLOTROTATION`, `DWGNAME`, `DWGPREFIX`, etc.).
* **DCL Dialog Engine (`load_dialog`, `new_dialog`, `start_dialog`, ...):**
  * Supports `@include "file.dcl"`, multi-line `+` string concatenation, `multiple_select = true` in `list_box`, and `client_data_tile` (`$data`).

---

## 2. Complete LibreLisp Built-in Function Index (223 Functions)

| Function | Function | Function | Function |
| :--- | :--- | :--- | :--- |
| `%` | `entmod` | `minusp` | `str` |
| `-` | `entnext` | `mode_tile` | `strcase` |
| `/=` | `entsel` | `new_dialog` | `strlen` |
| `1+` | `eval` | `nth` | `subst` |
| `1-` | `exit` | `null` | `substr` |
| `<` | `exp` | `number?` | `swap!` |
| `<=` | `expt` | `numberp` | `symbol` |
| `=` | `fill_image` | `open` | `tan` |
| `>` | `findfile` | `pix_image` | `tblnext` |
| `>=` | `first` | `polar` | `tblsearch` |
| `abs` | `fix` | `pr-str` | `term_dialog` |
| `acad_colordlg` | `float` | `prin1` | `terpri` |
| `acad_truecolordlg` | `fn?` | `princ` | `text_image` |
| `action_tile` | `gcd` | `print` | `throw` |
| `add_list` | `get` | `println` | `time-ms` |
| `alert` | `get-patterns` | `prn` | `timeout` |
| `angle` | `get_attr` | `prompt` | `type?` |
| `apply` | `get_tile` | `py-eval-float` | `unload_dialog` |
| `ascii` | `getangle` | `py-eval-integer` | `vals` |
| `assoc` | `getcorner` | `py-eval-string` | `vec` |
| `atan` | `getdist` | `py-eval-value` | `vector` |
| `atof` | `getenv` | `py-simple-file` | `vector_image` |
| `atoi` | `getfiled` | `py-simple-string` | `ver` |
| `atom` | `getint` | `rand` | `vl-consp` |
| `bla` | `getkword` | `rand-int` | `vl-directory-files` |
| `boolean?` | `getorient` | `read-char` | `vl-file-copy` |
| `bound?` | `getpoint` | `read-line` | `vl-file-delete` |
| `boundp` | `getreal` | `read-string` | `vl-file-directory-p` |
| `caddr` | `getstring` | `readline` | `vl-file-rename` |
| `cadr` | `getvar` | `regapp` | `vl-file-size` |
| `car` | `grdraw` | `rem` | `vl-file-systime` |
| `cdr` | `grtext` | `reset!` | `vl-filename-base` |
| `chr` | `grvecs` | `rest` | `vl-filename-directory` |
| `close` | `hash-map` | `reverse` | `vl-filename-extension` |
| `command` | `help` | `rtos` | `vl-filename-mktemp` |
| `concat` | `initget` | `run-script` | `vl-mkdir` |
| `conj` | `inters` | `script` | `vl-position` |
| `cons` | `itoa` | `seq` | `vl-prin1-to-string` |
| `contains?` | `keys` | `set_tile` | `vl-princ-to-string` |
| `copyright` | `keyword` | `setvar` | `vl-remove` |
| `cos` | `last` | `sin` | `vl-remove-if` |
| `count` | `license` | `slide_image` | `vl-remove-if-not` |
| `credits` | `list` | `slurp` | `vl-sort` |
| `deref` | `listp` | `snvalid` | `vl-string-left-trim` |
| `dimx_tile` | `load_dialog` | `sqrt` | `vl-string-right-trim` |
| `dimy_tile` | `log` | `ssadd` | `vl-string-search` |
| `dissoc` | `log10` | `ssdel` | `vl-string-subst` |
| `distance` | `logand` | `ssget` | `vl-string-trim` |
| `done_dialog` | `macro?` | `sslength` | `wcmatch` |
| `empty?` | `map` | `ssmemb` | `with-meta` |
| `end_image` | `mapcar` | `ssname` | `write-char` |
| `end_list` | `max` | `sssetfirst` | `write-line` |
| `entdel` | `member?` | `start_dialog` | `zero?` |
| `entget` | `meta` | `start_image` | `zerop` |
| `entlast` | `min` | `start_list` | `~ ` |
| `entmake` | `minus?` | `startapp` |  |

---

## 3. Complete LibrePython Class & Method Index (`import librecad`)

### `RS_PythonCore`

* `command(PyObject *args)`
* `snvalid(const char *symName, bool allowPipe = false)`
* `sslength(const char *ss)`
* `angle(PyObject *pnt1, PyObject *pnt2)`
* `distance(PyObject *pnt1, PyObject *pnt2)`
* `regapp(const char *appName)`
* `runScript(const char *path)`

### `RS_PythonDcl`

* `unloadDialog(int id)`
* `endList()`
* `endImage()`
* `termDialog()`
* `newDialog(const char *name, int id)`
* `setTile(const char *key, const char *val)`
* `modeTile(const char *key, int mode)`
* `actionTile(const char *id, const char *action)`
* `clientDataTile(const char *key, const char *data)`
* `loadDialog(const char *filename)`
* `startDialog()`
* `startImage(const char *key)`
* `addList(const char *val)`
* `dimxTile(const char *key)`
* `dimyTile(const char *key)`
* `doneDialog(int res=-1)`
* `fillImage(int x, int y, int width, int height, int color)`
* `pixImage(int x1, int y1, int x2, int y2, const char *path)`
* `textImage(int x1, int y1, int x2, int y2, const char *text, int color)`
* `slideImage(int x1, int y1, int x2, int y2, const char *path)`
* `vectorImage(int x1, int y1, int x2, int y2, int color)`

### `RS_PythonGui`

* `prompt(const char *prompt)`
* `initGet(const char *str="", int bit=0)`
* `MessageBox(const char *message)`
* `GetIntDialog(const char *prompt)`
* `GetDoubleDialog(const char *prompt)`
* `getPoint(const char *prompt = "", const RS_Vector basePoint=RS_Vector()`
* `getCorner(const char *prompt = "", const RS_Vector &basePoint=RS_Vector()`

### `RS_PythonLisp`

* `RunSimpleString(const char *cmd)`
* `RunSimpleFile(const char *filename)`
