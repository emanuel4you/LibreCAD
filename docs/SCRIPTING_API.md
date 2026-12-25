# LibreCAD Scripting API (LibreLisp & LibrePython)

Die Scripting-Schnittstelle (`RS_ScriptingApi`) stellt einheitliche CAD-, DXF-, XData-, AutoCAD-Script- und DCL-Funktionen für **LibreLisp** und **LibrePython** (`import librecad`) bereit.

---

## 1. Entities, DXF-Zugriff & XData (`-3`)

| Aufgabe | LibreLisp | LibrePython (`core = librecad.RS_PythonCore()`) |
| :--- | :--- | :--- |
| **Entity auslesen** | `(entget ename)` / `(entget ename '("APP"))` | `core.entget(ename)` / `core.entget(ename, ["APP"])` |
| **Entity erzeugen** | `(entmake '((0 . "LINE") (10 0 0) (11 10 10)))` | `core.entmake([(0, "LINE"), (10, 0, 0), (11, 10, 10)])` |
| **Entity ändern** | `(entmod entity-list)` | `core.entmod(entity_list)` |
| **Entity löschen** | `(entdel ename)` | `core.entdel(ename)` |
| **Letztes / nächstes Entity** | `(entlast)` / `(entnext [ename])` | `core.entlast()` / `core.entnext([ename])` |
| **Interaktive Auswahl** | `(entsel ["Prompt"])` | `core.entsel(["Prompt"])` |
| **XData AppID registrieren** | `(regapp "MYAPP")` | `core.regapp("MYAPP")` |

### Unterstützte DXF-Entity-Typen (`0`)
* **Basis-Geometrie:** `POINT`, `LINE`, `CIRCLE`, `ARC`, `ELLIPSE`, `LWPOLYLINE` (inkl. Bulge `42`), `POLYLINE`, `SOLID`, `XLINE`
* **Kurven & Flächen:** `SPLINE` (Kontrollpunkte `10`, Knoten `40` sowie Fit-Points `11`), `PARABOLA`, `HYPERBOLA`, `HATCH` (inkl. Boundary-Loops `91`–`93`), `WIPEOUT`, `IMAGE`
* **Text & Blöcke:** `TEXT`, `MTEXT`, `INSERT`, `LEADER`
* **Bemaßungen:** `DIMENSION` (`AcDbAlignedDimension`, `AcDbRotatedDimension`, `AcDbRadialDimension`, `AcDbDiametricDimension`, `AcDb3PointAngularDimension`, `AcDbOrdinateDimension`), `ARC_DIMENSION`
* **Erweiterte Objektdaten (XData):** DXF Group Code `-3` mit AppID (`1001`), Strings (`1000`), Layer-Refs (`1003`), Handles (`1005`), 3D-Koordinaten (`1010`), Floats (`1040`) und Integers (`1070` / `1071`).

---

## 2. AutoCAD-Kommandos & `.scr`-Skripte

| Aufgabe | LibreLisp | LibrePython |
| :--- | :--- | :--- |
| **CAD-Befehl ausführen** | `(command "_.LINE" '(0 0) '(100 50) "")` | `core.command(["_.LINE", (0, 0), (100, 50), ""])` |
| **AutoCAD-Script starten** | `(run-script "datei.scr")` / `(script "datei.scr")` | `core.runScript("datei.scr")` |

* Unterstützt `_.`-Präfixe, AutoCAD-Befehlsnamen (`PLINE`, `ERASE`, `RECTANG`, `ZOOM`, `PAN`, `HATCH`, `BLOCK`, `INSERT`, `DIMLINEAR` usw.), 2D/3D-Punkte, `""`/`nil` (Enter), `PAUSE` (`"\\"`), sowie `.scr`-Direktiven (`DELAY`, `RSCRIPT`, `PAUSE`, `;`-Kommentare).

---

## 3. Auswahlsätze (`Selection Sets`)

| Aufgabe | LibreLisp | LibrePython |
| :--- | :--- | :--- |
| **Auswahl (interaktiv / Filter)** | `(ssget [mode] [filter])` | `core.ssget([mode], [filter])` |
| **Anzahl / Element holen** | `(sslength ss)` / `(ssname ss idx)` | `core.sslength(ss)` / `core.ssname(ss, idx)` |
| **Hinzufügen / Entfernen** | `(ssadd ename ss)` / `(ssdel ename ss)` | `core.ssadd(ename, ss)` / `core.ssdel(ename, ss)` |
| **Mitgliedschaft prüfen** | `(ssmemb ename ss)` | `core.ssmemb(ename, ss)` |
| **Auswahl im Editor setzen** | `(sssetfirst nil ss)` | `core.sssetfirst(ss)` |

---

## 4. Symboltabellen, Schraffurmuster & Systemvariablen

| Aufgabe | LibreLisp | LibrePython |
| :--- | :--- | :--- |
| **Tabelle durchsuchen** | `(tblsearch "LAYER" "0" [T])` | `core.tblsearch("LAYER", "0", [True])` |
| **Tabelleneintrag iterieren** | `(tblnext "LTYPE" [T])` | `core.tblnext("LTYPE", [True])` |
| **Symbolnamen prüfen** | `(snvalid "Name")` | `core.snvalid("Name")` |
| **Schraffurmuster auflisten** | `(get-patterns)` | `core.getPatternNames()` |
| **Systemvariable lesen/setzen** | `(getvar "LTSCALE")` / `(setvar "LTSCALE" 2.0)` | `core.getvar("LTSCALE")` / `core.setvar("LTSCALE", 2.0)` |

* **Unterstützte Tabellen:** `LAYER`, `BLOCK`, `LTYPE`, `STYLE`, `DIMSTYLE`, `UCS`, `VIEW`.
* **Zusätzliche Systemvariablen:** `LTSCALE`, `CELTSCALE`, `TEXTSIZE`, `LIMMIN`, `LIMMAX`, `INSBASE`, `FILLMODE`, `SPLINESEGS`, `PLINEWID`, `FILLETRAD`, `CHAMFERA`, `CHAMFERB`, `PAPERSIZE`, `PAPERWIDTH`, `PAPERHEIGHT`, `PLOTSCALE`, `PLOTROTATION`, `DWGNAME`, `DWGPREFIX`.

---

## 5. Geometrie, Strings, Visual LISP & DCL

* **Geometrie & Eingabe:** `getpoint`, `getcorner`, `getdist`, `getangle`, `getorient`, `getreal`, `getint`, `getstring`, `getkword`, `initget`, `distance`, `angle`, `polar`, `inters`, `osnap`, `trans`
* **Strings & Dateien:** `itoa`, `rtos`, `atoi`, `atof`, `strcat`, `substr`, `strlen`, `strcase`, `wcmatch`, `findfile`, `getfiled`
* **Visual LISP (`vl-*`):** `vl-sort`, `vl-remove`, `vl-remove-if`, `vl-remove-if-not`, `vl-string-trim`, `vl-string-left-trim`, `vl-string-right-trim`, `vl-string-search`, `vl-string-subst`, `vl-princ-to-string`, `vl-prin1-to-string`, `vl-directory-files`, `vl-file-delete`, `vl-file-size`
* **DCL-Dialoge:** `load_dialog`, `unload_dialog`, `new_dialog`, `start_dialog`, `done_dialog`, `term_dialog`, `set_tile`, `get_tile`, `get_attr`, `mode_tile`, `action_tile`, `client_data_tile` (`$data`), `start_list`, `add_list`, `end_list`, `start_image`, `fill_image`, `vector_image`, `slide_image`, `end_image`, `acad_colordlg`, `acad_truecolordlg`
  * DCL-Syntax unterstützt `@include "datei.dcl"`, mehrzeilige `+`-String-Konkatenation und `multiple_select = true` in `list_box`.
