/*******************************************************************************
*
 This file is part of the LibreCAD project, a 2D CAD program

 Copyright (C) 2025 LibreCAD.org
 Copyright (C) 2025 emanuel

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 ******************************************************************************/

#include "rs_python.h"
#include "rs_python_core.h"
#include "rs_scriptingapi.h"
#include "rs_insert.h"
#include "rs_filterdxfrw.h"
#include "rs_settings.h"
#include "rs_layerlist.h"
#include "rs_blocklist.h"
#include "rs_block.h"

#include "lc_defaults.h"

#include "rs_point.h"
#include "rs_line.h"
#include "rs_arc.h"
#include "rs_circle.h"
#include "rs_polyline.h"
#include "rs_ellipse.h"
#include "rs_text.h"
#include "rs_mtext.h"
#include "rs_hatch.h"
#include "rs_image.h"
#include "rs_layer.h"
#include "lc_linetypenames.h"
#include "lc_colornumbers.h"

#include <cmath>
#include <map>
#include <cstring>

bool getApiData(PyObject *pList, RS_ScriptingApiData &apiData);

namespace {

bool extractPyPoint(PyObject* obj, RS_Vector& out, bool require3D = false)
{
    if (!PyTuple_Check(obj) && !PyList_Check(obj)) {
        PyErr_SetString(PyExc_TypeError, "point must be a tuple or list.");
        return false;
    }

    PyObject* seq = PySequence_Fast(obj, "point must be a sequence.");
    if (!seq) {
        return false;
    }

    Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
    if (n < 2 || (require3D && n < 3)) {
        Py_DECREF(seq);
        PyErr_SetString(PyExc_TypeError, "point must have at least x and y coordinates.");
        return false;
    }

    PyObject** items = PySequence_Fast_ITEMS(seq);
    out.x = PyFloat_AsDouble(items[0]);
    out.y = PyFloat_AsDouble(items[1]);
    out.z = (n >= 3) ? PyFloat_AsDouble(items[2]) : 0.0;
    out.valid = true;

    Py_DECREF(seq);
    return !PyErr_Occurred();
}

} // namespace

RS_Document* RS_PythonCore::getDocument() const
{
    return RS_SCRIPTINGAPI->getDocument();
}

RS_EntityContainer* RS_PythonCore::getContainer() const
{
    return RS_SCRIPTINGAPI->getContainer();
}

RS_Graphic* RS_PythonCore::getGraphic() const
{
    return RS_SCRIPTINGAPI->getGraphic();
}

static void dispatchPyCommandToken(PyObject *tok)
{
    if (!tok || tok == Py_None) {
        RS_SCRIPTINGAPI->command("");
        return;
    }
    if (PyUnicode_Check(tok)) {
        QString s = QString::fromUtf8(PyUnicode_AsUTF8(tok));
        if (s.isEmpty()) {
            RS_SCRIPTINGAPI->command("");
        } else if (s.contains(' ') && !s.startsWith('"')) {
            const QStringList parts = s.split(' ', Qt::SkipEmptyParts);
            for (const auto& p : parts) {
                RS_SCRIPTINGAPI->command(p);
            }
            if (s.endsWith(' ')) {
                RS_SCRIPTINGAPI->command("");
            }
        } else {
            RS_SCRIPTINGAPI->command(s);
        }
        return;
    }
    if (PyFloat_Check(tok)) {
        RS_SCRIPTINGAPI->command(QString::number(PyFloat_AsDouble(tok), 'g', 12));
        return;
    }
    if (PyLong_Check(tok)) {
        RS_SCRIPTINGAPI->command(QString::number(PyLong_AsLongLong(tok)));
        return;
    }
    if (PySequence_Check(tok)) {
        Py_ssize_t n = PySequence_Size(tok);
        if (n == 0) {
            RS_SCRIPTINGAPI->command("");
            return;
        }
        // Punkt-Tupel/-Liste (x, y[, z]) -> "x,y"
        if (n >= 2 && n <= 3) {
            PyObject* p0 = PySequence_GetItem(tok, 0);
            PyObject* p1 = PySequence_GetItem(tok, 1);
            bool isPoint = (p0 && (PyFloat_Check(p0) || PyLong_Check(p0))) &&
                           (p1 && (PyFloat_Check(p1) || PyLong_Check(p1)));
            if (isPoint) {
                double x = PyFloat_Check(p0) ? PyFloat_AsDouble(p0) : double(PyLong_AsLongLong(p0));
                double y = PyFloat_Check(p1) ? PyFloat_AsDouble(p1) : double(PyLong_AsLongLong(p1));
                Py_XDECREF(p0);
                Py_XDECREF(p1);
                RS_SCRIPTINGAPI->command(QString("%1,%2").arg(x, 0, 'g', 12).arg(y, 0, 'g', 12));
                return;
            }
            Py_XDECREF(p0);
            Py_XDECREF(p1);
        }
        // Sequenz von Befehls-Argumenten: ["_.LINE", (0, 0), (100, 50), ""]
        for (Py_ssize_t i = 0; i < n; ++i) {
            PyObject* item = PySequence_GetItem(tok, i);
            dispatchPyCommandToken(item);
            Py_XDECREF(item);
        }
    }
}

void RS_PythonCore::command(PyObject *args)
{
    dispatchPyCommandToken(args);
}

int RS_PythonCore::sslength(const char *ss)
{
    return RS_SCRIPTINGAPI->sslength(ss);
}

double RS_PythonCore::angle(PyObject *pnt1, PyObject *pnt2) const
{
    RS_Vector p1, p2;
    if (!extractPyPoint(pnt1, p1) || !extractPyPoint(pnt2, p2)) {
        return 0.0;
    }
    return std::atan2(p2.y - p1.y, p2.x - p1.x);
}

PyObject *RS_PythonCore::grdraw(PyObject *start, PyObject *end, int color, int highlight) const
{
    RS_Vector startPnt, endPnt;
    if (!extractPyPoint(start, startPnt) || !extractPyPoint(end, endPnt)) {
        return nullptr; // Exception wurde in extractPyPoint gesetzt
    }
    RS_SCRIPTINGAPI->grdraw(startPnt, endPnt, color, highlight > 0);
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::grvecs(PyObject *vlist, PyObject *trans) const
{
    Q_UNUSED(trans);
    if (!PyTuple_Check(vlist) && !PyList_Check(vlist)) {
        PyErr_SetString(PyExc_TypeError, "vlist must be a tuple or list.");
        return nullptr;
    }

    PyObject* seq = PySequence_Fast(vlist, "vlist must be a sequence.");
    if (!seq) {
        return nullptr;
    }

    Py_ssize_t n = PySequence_Fast_GET_SIZE(seq);
    if (n < 2) {
        Py_DECREF(seq);
        Py_RETURN_NONE;
    }

    PyObject** items = PySequence_Fast_ITEMS(seq);
    std::vector<grdraw_line_t> lines;
    int currentColor = 7;

    for (Py_ssize_t i = 0; i < n; ) {
        if (PyLong_Check(items[i])) {
            currentColor = static_cast<int>(PyLong_AsLong(items[i]));
            ++i;
        }
        if (i + 1 >= n) {
            break;
        }

        grdraw_line_t line;
        line.color = currentColor;
        if (!extractPyPoint(items[i++], line.start) || !extractPyPoint(items[i++], line.end)) {
            Py_DECREF(seq);
            return nullptr;
        }
        lines.push_back(line);
    }

    Py_DECREF(seq);
    if (!lines.empty()) {
        RS_SCRIPTINGAPI->grvecs(lines);
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::grtext(int flag, const char *msg) const
{
    if (msg && std::strcmp(msg, "") != 0 && RS_SCRIPTINGAPI->grtext(flag, msg)) {
        return PyUnicode_FromString(msg);
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::assoc(int needle, PyObject *args) const
{
    if (!PyList_Check(args)) {
        PyErr_SetString(PyExc_TypeError, "parameter must be an entity list.");
        return nullptr;
    }

    Py_ssize_t n = PyList_Size(args);
    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject* pTuple = PyList_GetItem(args, i); // borrowed
        if (!PyTuple_Check(pTuple) || PyTuple_Size(pTuple) < 1) {
            PyErr_SetString(PyExc_TypeError, "list items must be non-empty tuples.");
            return nullptr;
        }
        PyObject* pGc = PyTuple_GetItem(pTuple, 0);
        if (!PyLong_Check(pGc)) {
            PyErr_SetString(PyExc_TypeError, "first tuple item must be an integer.");
            return nullptr;
        }
        if (PyLong_AsLong(pGc) == needle) {
            Py_INCREF(pTuple); // Pflicht: New Reference zurückgeben!
            return pTuple;
        }
    }

    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entlast() const
{
    unsigned int id = RS_SCRIPTINGAPI->entlast();
    if (id > 0) {
        return PyUnicode_FromString(RS_SCRIPTINGAPI->getEntityName(id).c_str());
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entdel(const char *ename) const
{
    if (RS_SCRIPTINGAPI->entdel(RS_SCRIPTINGAPI->getEntityId(ename))) {
        return PyUnicode_FromString(ename);
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entmake(PyObject *args) const
{
    if (!PyList_Check(args)) {
        PyErr_SetString(PyExc_TypeError, "parameter must be an entity list.");
        return nullptr;
    }

    RS_ScriptingApiData apiData;
    if (!getApiData(args, apiData)) {
        return PyErr_Occurred() ? nullptr : Py_None;
    }
    if (apiData.etype.isEmpty()) {
        Py_RETURN_NONE;
    }

    if (RS_SCRIPTINGAPI->entmake(apiData)) {
        return entget(RS_SCRIPTINGAPI->getEntityName(RS_SCRIPTINGAPI->entlast()).c_str());
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entmod(PyObject *args) const
{
    if (!PyList_Check(args)) {
        PyErr_SetString(PyExc_TypeError, "parameter must be an entity list.");
        return nullptr;
    }

    unsigned int entityId = 0;
    Py_ssize_t n = PyList_Size(args);

    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject* pTuple = PyList_GetItem(args, i);
        if (!PyTuple_Check(pTuple) || PyTuple_Size(pTuple) < 2) {
            PyErr_SetString(PyExc_TypeError, "list items must be tuples of size >= 2.");
            return nullptr;
        }
        PyObject* pGc = PyTuple_GetItem(pTuple, 0);
        if (!PyLong_Check(pGc)) {
            PyErr_SetString(PyExc_TypeError, "first tuple item must be an integer.");
            return nullptr;
        }
        if (PyLong_AsLong(pGc) == -1) {
            PyObject* pValue = PyTuple_GetItem(pTuple, 1);
            if (!PyUnicode_Check(pValue)) {
                PyErr_SetString(PyExc_TypeError, "entity name for group code -1 must be a string.");
                return nullptr;
            }
            entityId = RS_SCRIPTINGAPI->getEntityId(PyUnicode_AsUTF8(pValue));
            break;
        }
    }

    if (entityId == 0) {
        Py_RETURN_NONE;
    }

    RS_EntityContainer* entityContainer = RS_SCRIPTINGAPI->getContainer();
    if (entityContainer && entityContainer->count()) {
        for (auto entity : *entityContainer) {
            if (entity->getId() == entityId) {
                RS_ScriptingApiData apiData;
                apiData.pen = entity->getPen(false);
                if (!getApiData(args, apiData)) {
                    return PyErr_Occurred() ? nullptr : Py_None;
                }
                if (apiData.id.empty()) {
                    Py_RETURN_NONE;
                }
                if (RS_SCRIPTINGAPI->entmod(entity, apiData)) {
                    return entget(RS_SCRIPTINGAPI->getEntityName(apiData.id.front()).c_str());
                }
            }
        }
    }

    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entnext(const char *ename) const
{
    unsigned int id = (!ename || std::strcmp(ename, "") == 0)
        ? RS_SCRIPTINGAPI->entnext()
        : RS_SCRIPTINGAPI->entnext(RS_SCRIPTINGAPI->getEntityId(ename));

    if (id > 0) {
        return PyUnicode_FromString(RS_SCRIPTINGAPI->getEntityName(id).c_str());
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::entsel(const char* prompt) const
{
    QString prom = "Select object:";
    unsigned long id = 0;
    RS_Vector result;

    // Fix: != 0 statt == 0!
    if (prompt && std::strcmp(prompt, "") != 0) {
        prom = prompt;
    }

    if (RS_SCRIPTINGAPI->entsel(Py_CommandEdit, QObject::tr(qUtf8Printable(prom)), id, result)) {
        return Py_BuildValue("(s(ddd))", RS_SCRIPTINGAPI->getEntityName(id).c_str(),
                             result.x, result.y, result.z);
    }
    Py_RETURN_NONE;
}

bool RS_PythonCore::runScript(const char *path) const
{
    return path && RS_SCRIPTINGAPI->runScript(QString::fromUtf8(path));
}

PyObject *RS_PythonCore::getPatternNames() const
{
    auto names = RS_SCRIPTINGAPI->getPatternNames();
    PyObject* list = PyList_New(static_cast<Py_ssize_t>(names.size()));
    for (size_t i = 0; i < names.size(); ++i) {
        PyList_SetItem(list, static_cast<Py_ssize_t>(i), PyUnicode_FromString(names[i].c_str()));
    }
    return list;
}

bool RS_PythonCore::regapp(const char *appName) const
{
    return appName && RS_SCRIPTINGAPI->regapp(QString::fromUtf8(appName));
}

PyObject *RS_PythonCore::entget(const char *ename, PyObject *apps) const
{
    std::vector<QString> appFilter;
    if (apps && apps != Py_None) {
        if (PyUnicode_Check(apps)) {
            appFilter.push_back(QString::fromUtf8(PyUnicode_AsUTF8(apps)));
        } else if (PySequence_Check(apps)) {
            Py_ssize_t n = PySequence_Size(apps);
            for (Py_ssize_t i = 0; i < n; ++i) {
                PyObject* item = PySequence_GetItem(apps, i);
                if (item && PyUnicode_Check(item)) {
                    appFilter.push_back(QString::fromUtf8(PyUnicode_AsUTF8(item)));
                }
                Py_XDECREF(item);
            }
        }
    }

    RS_ScriptingApiData d;
    unsigned int id = RS_SCRIPTINGAPI->getEntityId(ename);
    if (!RS_SCRIPTINGAPI->entget(id, d, appFilter)) {
        Py_RETURN_NONE;
    }

    PyObject* list = PyList_New(0);
    auto addTuple = [&](PyObject* tup) {
        if (tup) {
            PyList_Append(list, tup);
            Py_DECREF(tup);
        }
    };
    auto addStr = [&](int gc, const QString& val) { addTuple(Py_BuildValue("(is)", gc, qUtf8Printable(val))); };
    auto addInt = [&](int gc, int val)            { addTuple(Py_BuildValue("(ii)", gc, val)); };
    auto addDbl = [&](int gc, double val)         { addTuple(Py_BuildValue("(id)", gc, val)); };
    auto addPt  = [&](int gc, const RS_Vector& v, bool is2D = false) {
        addTuple(is2D ? Py_BuildValue("(idd)", gc, v.x, v.y)
                      : Py_BuildValue("(iddd)", gc, v.x, v.y, v.z));
    };

    addTuple(Py_BuildValue("(is)", -1, ename));
    addStr(0, d.etype);
    if (d.parentId > 0) addInt(330, static_cast<int>(d.parentId));
    addStr(5, d.handle);
    if (!d.linetype.isEmpty()) addStr(6, d.linetype);
    if (!d.gc_lineWidth.empty()) addDbl(48, d.dxfWidth);
    if (!d.gc_62.empty()) {
        addInt(62, d.gc_62.front());
        if (d.exactRgb >= 0) addInt(420, d.exactRgb);
    }

    if (!d.gc_100.empty()) addStr(100, d.gc_100[0]);
    addInt(67, 0);
    addTuple(Py_BuildValue("(is)", 410, "Model"));
    addStr(8, d.layer);
    if (d.gc_100.size() > 1) addStr(100, d.gc_100[1]);

    if (d.etype == "LWPOLYLINE") {
        for (size_t i = 0; i < d.gc_10.size(); ++i) {
            addPt(10, d.gc_10[i], true);
            addDbl(40, i < d.gc_40.size() ? d.gc_40[i] : 0.0);
            addDbl(41, i < d.gc_41.size() ? d.gc_41[i] : 0.0);
            addDbl(42, i < d.gc_42.size() ? d.gc_42[i] : 0.0);
        }
        if (!d.gc_70.empty()) addInt(70, d.gc_70.front());
    }
    else if (d.etype == "SPLINE") {
        if (!d.gc_70.empty()) addInt(70, d.gc_70.front());
        if (!d.gc_71.empty()) addInt(71, d.gc_71.front());
        if (!d.gc_72.empty()) addInt(72, d.gc_72.front());
        if (!d.gc_73.empty()) addInt(73, d.gc_73.front());
        if (!d.gc_74.empty()) addInt(74, d.gc_74.front());
        if (!d.gc_42.empty()) addDbl(42, d.gc_42.front());
        if (!d.gc_43.empty()) addDbl(43, d.gc_43.front());
        if (!d.gc_44.empty()) addDbl(44, d.gc_44.front());
        for (const auto& cp : d.gc_10) addPt(10, cp);
        for (const auto& fp : d.gc_11) addPt(11, fp);
        for (double k : d.gc_40) addDbl(40, k);
    }
    else if (d.etype == "IMAGE") {
        if (!d.gc_10.empty()) addPt(10, d.gc_10.front());
        if (!d.gc_11.empty()) addPt(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPt(12, d.gc_12.front());
        if (!d.gc_13.empty()) addPt(13, d.gc_13.front(), true);
        addStr(340, d.text);
        if (!d.gc_70.empty())  addInt(70, d.gc_70.front());
        if (!d.gc_280.empty()) addInt(280, d.gc_280.front());
        if (!d.gc_281.empty()) addInt(281, d.gc_281.front());
        if (!d.gc_282.empty()) addInt(282, d.gc_282.front());
        if (!d.gc_283.empty()) addInt(283, d.gc_283.front());
        if (!d.gc_71.empty())  addInt(71, d.gc_71.front());
        for (const auto& c : d.gc_14) addPt(14, c);
    }
    else {
        if (!d.block.isEmpty()) addStr(2, d.block);
        if (!d.style.isEmpty()) addStr(d.etype == "DIMENSION" ? 3 : 7, d.style);
        if (!d.text.isEmpty())  addStr(1, d.text);

        for (const auto& v : d.gc_10) addPt(10, v);
        for (const auto& v : d.gc_11) addPt(11, v);
        for (const auto& v : d.gc_12) addPt(12, v);
        for (const auto& v : d.gc_13) addPt(13, v);
        for (const auto& v : d.gc_14) addPt(14, v);
        for (const auto& v : d.gc_15) addPt(15, v);
        for (const auto& v : d.gc_16) addPt(16, v);

        for (double v : d.gc_40) addDbl(40, v);
        for (double v : d.gc_41) addDbl(41, v);
        for (double v : d.gc_42) addDbl(42, v);
        for (double v : d.gc_43) addDbl(43, v);
        for (double v : d.gc_44) addDbl(44, v);
        for (double v : d.gc_45) addDbl(45, v);

        for (double v : d.gc_50) addDbl(50, v);
        for (double v : d.gc_51) addDbl(51, v);
        for (double v : d.gc_52) addDbl(52, v);

        for (int v : d.gc_70) addInt(70, v);
        for (int v : d.gc_71) addInt(71, v);
        for (int v : d.gc_72) addInt(72, v);
        for (int v : d.gc_73) addInt(73, v);
        for (int v : d.gc_91) addInt(91, v);
        for (int v : d.gc_92) addInt(92, v);
        for (int v : d.gc_93) addInt(93, v);

        if (d.gc_100.size() > 2) addStr(100, d.gc_100[2]);
    }

    if (d.etype != "DIMENSION") {
        addPt(210, RS_Vector(0.0, 0.0, 1.0));
    }

    if (!d.xdata.empty()) {
        PyObject* appsList = PyList_New(0);
        PyObject* curTags = nullptr;
        QString curAppName;

        auto flushApp = [&]() {
            if (curTags) {
                PyObject* appTup = Py_BuildValue("(sO)", qUtf8Printable(curAppName), curTags);
                PyList_Append(appsList, appTup);
                Py_DECREF(appTup);
                Py_DECREF(curTags);
                curTags = nullptr;
            }
        };

        for (const auto& var : d.xdata) {
            if (!var) continue;
            if (var->code() == 1001 && var->type() == DRW_Variant::STRING && var->content.s) {
                flushApp();
                curAppName = QString::fromStdString(*var->content.s);
                curTags = PyList_New(0);
                continue;
            }
            if (!curTags) continue;

            PyObject* tagTup = nullptr;
            if (var->type() == DRW_Variant::STRING && var->content.s) {
                tagTup = Py_BuildValue("(is)", var->code(), var->content.s->c_str());
            } else if (var->type() == DRW_Variant::INTEGER) {
                tagTup = Py_BuildValue("(ii)", var->code(), var->content.i);
            } else if (var->type() == DRW_Variant::INTEGER64) {
                tagTup = Py_BuildValue("(iL)", var->code(), static_cast<long long>(var->content.i64));
            } else if (var->type() == DRW_Variant::DOUBLE) {
                tagTup = Py_BuildValue("(id)", var->code(), var->content.d);
            } else if (var->type() == DRW_Variant::COORD && var->content.v) {
                tagTup = Py_BuildValue("(iddd)", var->code(), var->content.v->x, var->content.v->y, var->content.v->z);
            }
            if (tagTup) {
                PyList_Append(curTags, tagTup);
                Py_DECREF(tagTup);
            }
        }
        flushApp();

        if (PyList_Size(appsList) > 0) {
            PyObject* xRoot = Py_BuildValue("(iO)", -3, appsList);
            PyList_Append(list, xRoot);
            Py_DECREF(xRoot);
        }
        Py_DECREF(appsList);
    }

    return list;
}

PyObject *RS_PythonCore::polar(PyObject *pnt, double ang, double dist) const
{
    RS_Vector p;
    if (!extractPyPoint(pnt, p)) {
        return nullptr;
    }

    if (PySequence_Size(pnt) > 2) {
        return Py_BuildValue("(ddd)", p.x + dist * std::sin(ang),
                                      p.y + dist * std::cos(ang),
                                      p.z);
    }
    return Py_BuildValue("(dd)", p.x + dist * std::sin(ang),
                                 p.y + dist * std::cos(ang));
}

PyObject *RS_PythonCore::ssadd(const char *ename, const char *ss) const
{
    unsigned int id = 0;
    unsigned int ssId = 0;
    unsigned int newss = 0;

    if ((ename && std::strcmp(ename, "") != 0) || (ss && std::strcmp(ss, "") != 0)) {
        id = RS_SCRIPTINGAPI->getEntityId(ename);
        ssId = RS_SCRIPTINGAPI->getSelectionId(ss);
    }

    if (RS_SCRIPTINGAPI->ssadd(id, ssId, newss)) {
        return PyUnicode_FromString(RS_SCRIPTINGAPI->getSelectionName(newss).c_str());
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::ssdel(const char *ename, const char *ss) const
{
    if (RS_SCRIPTINGAPI->ssdel(RS_SCRIPTINGAPI->getEntityId(ename), RS_SCRIPTINGAPI->getSelectionId(ss))) {
        return PyUnicode_FromString(ss);
    }
    Py_RETURN_NONE;
}


PyObject *RS_PythonCore::ssname(const char *ss, unsigned int idx) const
{
    unsigned int id = 0;
    if (RS_SCRIPTINGAPI->ssname(RS_SCRIPTINGAPI->getSelectionId(ss), idx, id)) {
        return PyUnicode_FromString(RS_SCRIPTINGAPI->getEntityName(id).c_str());
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::setvar(const char *id, PyObject *args) const
{
    double v1 = 0.0, v2 = 0.0;
    std::string str_value;

    if (PyLong_Check(args)) {
        v1 = static_cast<double>(PyLong_AsLong(args));
    }
    else if (PyFloat_Check(args)) {
        v1 = PyFloat_AsDouble(args);
    }
    else if (PyUnicode_Check(args)) {
        str_value = PyUnicode_AsUTF8(args);
    }
    else if (PyTuple_Check(args) || PyList_Check(args)) {
        RS_Vector vec;
        if (!extractPyPoint(args, vec)) {
            return nullptr;
        }
        v1 = vec.x;
        v2 = vec.y;
    }
    else {
        PyErr_SetString(PyExc_TypeError, "unsupported value type for setvar.");
        return nullptr;
    }

    if (!RS_SCRIPTINGAPI->setvar(id, v1, v2, str_value.c_str())) {
        PyErr_SetString(PyExc_ValueError, "cannot set SYSVAR.");
        return nullptr;
    }

    return getvar(id);
}

PyObject *RS_PythonCore::getvar(const char *id) const
{
    int int_result = 0;
    double v1_result = 0.0;
    double v2_result = 0.0;
    double v3_result = 0.0;
    std::string str_result;

    RS_ScriptingApi::SysVarResult val = RS_SCRIPTINGAPI->getvar(id, int_result, v1_result, v2_result, v3_result, str_result);

    switch (val) {
        case RS_ScriptingApi::Int:      return Py_BuildValue("i", int_result);
        case RS_ScriptingApi::Double:   return Py_BuildValue("d", v1_result);
        case RS_ScriptingApi::Vector2D: return Py_BuildValue("(dd)", v1_result, v2_result);
        case RS_ScriptingApi::Vector3D: return Py_BuildValue("(ddd)", v1_result, v2_result, v3_result);
        case RS_ScriptingApi::String:   return Py_BuildValue("s", str_result.c_str());
        default: break;
    }

    Py_RETURN_NONE;
}

double RS_PythonCore::distance(PyObject *pnt1, PyObject *pnt2) const
{
    RS_Vector p1, p2;
    if (!extractPyPoint(pnt1, p1) || !extractPyPoint(pnt2, p2)) {
        return 0.0;
    }
    return p1.distanceTo(p2);
}

PyObject *RS_PythonCore::inters(PyObject *pnt1, PyObject *pnt2, PyObject *pnt3, PyObject *pnt4, PyObject *onseg) const
{
    RS_Vector p1, p2, p3, p4;
    if (!extractPyPoint(pnt1, p1) || !extractPyPoint(pnt2, p2) ||
        !extractPyPoint(pnt3, p3) || !extractPyPoint(pnt4, p4)) {
        return nullptr;
    }

    bool checkSegment = (onseg == nullptr || onseg == Py_None) ? true : (PyObject_IsTrue(onseg) == 1);

    double denom = (p1.x - p2.x) * (p3.y - p4.y) - (p1.y - p2.y) * (p3.x - p4.x);
    if (std::abs(denom) < 1e-12) {
        Py_RETURN_NONE;
    }

    double t = ((p1.x - p3.x) * (p3.y - p4.y) - (p1.y - p3.y) * (p3.x - p4.x)) / denom;
    double u = -((p1.x - p2.x) * (p1.y - p3.y) - (p1.y - p2.y) * (p1.x - p3.x)) / denom;

    if (checkSegment && (t < -1e-9 || t > 1.0 + 1e-9 || u < -1e-9 || u > 1.0 + 1e-9)) {
        Py_RETURN_NONE;
    }

    double ix = p1.x + t * (p2.x - p1.x);
    double iy = p1.y + t * (p2.y - p1.y);
    double iz = p1.z + t * (p2.z - p1.z);

    if (PySequence_Size(pnt1) == 2 && PySequence_Size(pnt2) == 2 &&
        PySequence_Size(pnt3) == 2 && PySequence_Size(pnt4) == 2) {
        return Py_BuildValue("(dd)", ix, iy);
    }
    return Py_BuildValue("(ddd)", ix, iy, iz);
}

PyObject *RS_PythonCore::ssmemb(const char *ename, const char *ss) const
{
    if (RS_SCRIPTINGAPI->ssmemb(RS_SCRIPTINGAPI->getEntityId(ename), RS_SCRIPTINGAPI->getSelectionId(ss))) {
        return PyUnicode_FromString(ename);
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::sssetfirst(PyObject *grips, PyObject *pickset) const
{
    Q_UNUSED(grips);
    if (!pickset || pickset == Py_None) {
        RS_SCRIPTINGAPI->sssetfirst(0);
        Py_RETURN_NONE;
    }
    if (!PyUnicode_Check(pickset)) {
        PyErr_SetString(PyExc_TypeError, "pickset must be a selection set name or None.");
        return nullptr;
    }

    const char* ssName = PyUnicode_AsUTF8(pickset);
    unsigned int ssId = RS_SCRIPTINGAPI->getSelectionId(ssName);
    if (RS_SCRIPTINGAPI->sssetfirst(ssId)) {
        return Py_BuildValue("(Os)", Py_None, ssName);
    }
    Py_RETURN_NONE;
}

PyObject *RS_PythonCore::ssget(PyObject *mode, PyObject *filter) const
{
    unsigned int id = 0;

    // Interaktive Auswahl: ssget() oder ssget(None)
    if (!mode || mode == Py_None) {
        if (RS_SCRIPTINGAPI->getSelection(id)) {
            return PyUnicode_FromString(RS_SCRIPTINGAPI->getSelectionName(id).c_str());
        }
        Py_RETURN_NONE;
    }

    if (!PyUnicode_Check(mode)) {
        PyErr_SetString(PyExc_TypeError, "mode must be a string (e.g. 'X' or 'A') or None.");
        return nullptr;
    }

    QString modeStr = QString::fromUtf8(PyUnicode_AsUTF8(mode)).toUpper();
    if (modeStr == "X") {
        if (filter && filter != Py_None) {
            if (!PyList_Check(filter)) {
                PyErr_SetString(PyExc_TypeError, "filter must be a list of DXF tuples.");
                return nullptr;
            }
            RS_ScriptingApiData apiData;
            if (!getApiData(filter, apiData)) {
                return nullptr;
            }
            if (RS_SCRIPTINGAPI->ssgetByData(apiData, id)) {
                return PyUnicode_FromString(RS_SCRIPTINGAPI->getSelectionName(id).c_str());
            }
            Py_RETURN_NONE;
        }
        if (RS_SCRIPTINGAPI->ssgetAll(id)) {
            return PyUnicode_FromString(RS_SCRIPTINGAPI->getSelectionName(id).c_str());
        }
        Py_RETURN_NONE;
    }
    else if (modeStr == "A") {
        if (RS_SCRIPTINGAPI->ssgetAll(id)) {
            return PyUnicode_FromString(RS_SCRIPTINGAPI->getSelectionName(id).c_str());
        }
        Py_RETURN_NONE;
    }

    Py_RETURN_NONE;
}

bool RS_PythonCore::snvalid(const char *symName, bool allowPipe) const
{
    if (!symName) return false;
    std::string s(symName);
    if (s.empty() || s.size() > 255) return false;

    for (char c : s) {
        switch (c) {
            case '<': case '>': case '/': case '\\': case '"':
            case ':': case ';': case '?': case '*': case ',':
            case '=': case '`':
                return false;
            case '|':
                if (!allowPipe) return false;
                break;
            default:
                break;
        }
    }
    return true;
}

static PyObject* buildPySymbolRecord(const RS_ScriptingApiData& d)
{
    PyObject* list = PyList_New(0);
    auto addTuple = [&](PyObject* tup) {
        if (tup) {
            PyList_Append(list, tup);
            Py_DECREF(tup);
        }
    };
    auto addStr = [&](int gc, const QString& val) { addTuple(Py_BuildValue("(is)", gc, qUtf8Printable(val))); };
    auto addInt = [&](int gc, int val)            { addTuple(Py_BuildValue("(ii)", gc, val)); };
    auto addDbl = [&](int gc, double val)         { addTuple(Py_BuildValue("(id)", gc, val)); };
    auto addPt  = [&](int gc, const RS_Vector& v, bool is2D = false) {
        addTuple(is2D ? Py_BuildValue("(idd)", gc, v.x, v.y)
                      : Py_BuildValue("(iddd)", gc, v.x, v.y, v.z));
    };

    addStr(0, d.etype);
    addStr(2, (d.etype == "LAYER") ? d.layer : d.block);
    if (!d.gc_70.empty()) addInt(70, d.gc_70.front());

    if (d.etype == "LAYER") {
        if (!d.gc_62.empty()) addInt(62, d.gc_62.front());
        if (!d.linetype.isEmpty()) addStr(6, d.linetype);
    }
    else if (d.etype == "BLOCK") {
        if (!d.gc_10.empty()) addPt(10, d.gc_10.front());
        if (!d.handle.isEmpty()) addStr(-2, d.handle);
    }
    else if (d.etype == "LTYPE") {
        addStr(3, d.text);
        if (!d.gc_72.empty()) addInt(72, d.gc_72.front());
        if (!d.gc_73.empty()) addInt(73, d.gc_73.front());
        if (!d.gc_41.empty()) addDbl(40, d.gc_41.front());
        for (double dash : d.gc_40) addDbl(49, dash);
    }
    else if (d.etype == "STYLE") {
        if (!d.gc_40.empty()) addDbl(40, d.gc_40.front());
        if (!d.gc_41.empty()) addDbl(41, d.gc_41.front());
        if (!d.gc_50.empty()) addDbl(50, d.gc_50.front());
        if (!d.gc_71.empty()) addInt(71, d.gc_71.front());
        if (!d.gc_42.empty()) addDbl(42, d.gc_42.front());
        addStr(3, d.style);
    }
    else if (d.etype == "DIMSTYLE") {
        if (!d.gc_40.empty()) addDbl(40, d.gc_40.front());
        if (!d.gc_41.empty()) addDbl(41, d.gc_41.front());
        if (!d.gc_42.empty()) addDbl(42, d.gc_42.front());
        if (!d.gc_44.empty()) addDbl(44, d.gc_44.front());
    }
    else if (d.etype == "UCS") {
        if (!d.gc_10.empty()) addPt(10, d.gc_10.front());
        if (!d.gc_11.empty()) addPt(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPt(12, d.gc_12.front());
        if (!d.gc_71.empty()) addInt(71, d.gc_71.front());
    }
    else if (d.etype == "VIEW") {
        if (!d.gc_40.empty()) addDbl(40, d.gc_40.front());
        if (!d.gc_41.empty()) addDbl(41, d.gc_41.front());
        if (!d.gc_10.empty()) addPt(10, d.gc_10.front(), true);
        if (!d.gc_11.empty()) addPt(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPt(12, d.gc_12.front());
        if (!d.gc_42.empty()) addDbl(42, d.gc_42.front());
        if (!d.gc_50.empty()) addDbl(50, d.gc_50.front());
    }

    return list;
}

PyObject *RS_PythonCore::tblsearch(const char *tableName, const char *symbolName, bool setNext) const
{
    if (!tableName || !symbolName) {
        Py_RETURN_NONE;
    }
    RS_ScriptingApiData d;
    if (!RS_SCRIPTINGAPI->tblsearch(QString::fromUtf8(tableName), QString::fromUtf8(symbolName), setNext, d)) {
        Py_RETURN_NONE;
    }
    return buildPySymbolRecord(d);
}

PyObject *RS_PythonCore::tblnext(const char *tableName, bool rewind) const
{
    if (!tableName) {
        Py_RETURN_NONE;
    }
    RS_ScriptingApiData d;
    if (!RS_SCRIPTINGAPI->tblnext(QString::fromUtf8(tableName), rewind, d)) {
        Py_RETURN_NONE;
    }
    return buildPySymbolRecord(d);
}

static bool parsePyDxfPoint(PyObject* pTuple, std::vector<RS_Vector>& target)
{
    Py_ssize_t sz = PyTuple_Size(pTuple);
    if (sz < 3) {
        PyErr_SetString(PyExc_ValueError, "point tuple must contain at least (gc, x, y).");
        return false;
    }

    auto readNum = [](PyObject* obj, double& out) -> bool {
        if (!PyNumber_Check(obj)) {
            PyErr_SetString(PyExc_TypeError, "coordinate must be a number.");
            return false;
        }
        out = PyFloat_AsDouble(obj);
        return !PyErr_Occurred();
    };

    RS_Vector pnt;
    if (!readNum(PyTuple_GetItem(pTuple, 1), pnt.x) ||
        !readNum(PyTuple_GetItem(pTuple, 2), pnt.y)) {
        return false;
    }
    if (sz > 3 && !readNum(PyTuple_GetItem(pTuple, 3), pnt.z)) {
        return false;
    }
    target.push_back(pnt);
    return true;
}

static bool parsePyDouble(PyObject* pTuple, std::vector<double>& target)
{
    PyObject* pValue = PyTuple_GetItem(pTuple, 1);
    if (!PyNumber_Check(pValue)) {
        PyErr_SetString(PyExc_TypeError, "tuple item must be a number.");
        return false;
    }
    target.push_back(PyFloat_AsDouble(pValue));
    return !PyErr_Occurred();
}

static bool parsePyInt(PyObject* pTuple, std::vector<int>& target)
{
    PyObject* pValue = PyTuple_GetItem(pTuple, 1);
    if (!PyLong_Check(pValue)) {
        PyErr_SetString(PyExc_TypeError, "tuple item must be an integer.");
        return false;
    }
    target.push_back(static_cast<int>(PyLong_AsLong(pValue)));
    return true;
}

static bool parsePyString(PyObject* pTuple, QString& target)
{
    PyObject* pValue = PyTuple_GetItem(pTuple, 1);
    if (!PyUnicode_Check(pValue)) {
        PyErr_SetString(PyExc_TypeError, "tuple item must be a string.");
        return false;
    }
    target = PyUnicode_AsUTF8(pValue);
    return true;
}

bool getApiData(PyObject *pList, RS_ScriptingApiData &apiData)
{
    Py_ssize_t n = PyList_Size(pList);

    for (Py_ssize_t i = 0; i < n; i++) {
        PyObject* pTuple = PyList_GetItem(pList, i);
        if (!PyTuple_Check(pTuple) || PyTuple_Size(pTuple) < 2) {
            PyErr_SetString(PyExc_TypeError, "list items must be tuples of size >= 2.");
            return false;
        }
        PyObject* pGc = PyTuple_GetItem(pTuple, 0);
        if (!PyLong_Check(pGc)) {
            PyErr_SetString(PyExc_TypeError, "first tuple item must be an integer.");
            return false;
        }

        int gc = static_cast<int>(PyLong_AsLong(pGc));
        switch (gc) {
            case -3: {
                PyObject* appsSeq = PyTuple_GetItem(pTuple, 1);
                if (appsSeq && PySequence_Check(appsSeq)) {
                    Py_ssize_t appCount = PySequence_Size(appsSeq);
                    for (Py_ssize_t ai = 0; ai < appCount; ++ai) {
                        PyObject* appEntry = PySequence_GetItem(appsSeq, ai);
                        if (appEntry && PySequence_Check(appEntry) && PySequence_Size(appEntry) >= 2) {
                            PyObject* pAppName = PySequence_GetItem(appEntry, 0);
                            PyObject* pTags = PySequence_GetItem(appEntry, 1);
                            if (pAppName && PyUnicode_Check(pAppName) && pTags && PySequence_Check(pTags)) {
                                apiData.xdata.push_back(std::make_shared<DRW_Variant>(1001, std::string(PyUnicode_AsUTF8(pAppName))));
                                Py_ssize_t tCount = PySequence_Size(pTags);
                                for (Py_ssize_t ti = 0; ti < tCount; ++ti) {
                                    PyObject* tag = PySequence_GetItem(pTags, ti);
                                    if (tag && PyTuple_Check(tag) && PyTuple_Size(tag) >= 2) {
                                        int xCode = static_cast<int>(PyLong_AsLong(PyTuple_GetItem(tag, 0)));
                                        PyObject* xVal = PyTuple_GetItem(tag, 1);
                                        if (PyUnicode_Check(xVal)) {
                                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode, std::string(PyUnicode_AsUTF8(xVal)), xCode == 1003));
                                        } else if (PyLong_Check(xVal)) {
                                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode, static_cast<std::int32_t>(PyLong_AsLong(xVal))));
                                        } else if (PyFloat_Check(xVal)) {
                                            if (PyTuple_Size(tag) >= 4) {
                                                double x = PyFloat_AsDouble(PyTuple_GetItem(tag, 1));
                                                double y = PyFloat_AsDouble(PyTuple_GetItem(tag, 2));
                                                double z = PyFloat_AsDouble(PyTuple_GetItem(tag, 3));
                                                apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode, DRW_Coord(x, y, z)));
                                            } else {
                                                apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode, PyFloat_AsDouble(xVal)));
                                            }
                                        }
                                    }
                                    Py_XDECREF(tag);
                                }
                            }
                            Py_XDECREF(pAppName);
                            Py_XDECREF(pTags);
                        }
                        Py_XDECREF(appEntry);
                    }
                }
                break;
            }
            case -1: {
                PyObject* pValue = PyTuple_GetItem(pTuple, 1);
                if (!PyUnicode_Check(pValue)) {
                    PyErr_SetString(PyExc_TypeError, "entity name for group code -1 must be a string.");
                    return false;
                }
                apiData.id.push_back({ RS_SCRIPTINGAPI->getEntityId(PyUnicode_AsUTF8(pValue)) });
                break;
            }
            case 0:  if (!parsePyString(pTuple, apiData.etype)) return false; break;
            case 1:  if (!parsePyString(pTuple, apiData.text))  return false; break;
            case 2:  if (!parsePyString(pTuple, apiData.block)) return false; break;
            case 6: {
                if (!parsePyString(pTuple, apiData.linetype)) return false;
                apiData.pen.setLineType(LC_LineTypeNames::nameToLineType(apiData.linetype));
                break;
            }
            case 7:  if (!parsePyString(pTuple, apiData.style)) return false; break;
            case 8:  if (!parsePyString(pTuple, apiData.layer)) return false; break;

            case 10: if (!parsePyDxfPoint(pTuple, apiData.gc_10)) return false; break;
            case 11: if (!parsePyDxfPoint(pTuple, apiData.gc_11)) return false; break;
            case 12: if (!parsePyDxfPoint(pTuple, apiData.gc_12)) return false; break;
            case 13: if (!parsePyDxfPoint(pTuple, apiData.gc_13)) return false; break;
            case 14: if (!parsePyDxfPoint(pTuple, apiData.gc_14)) return false; break;
            case 15: if (!parsePyDxfPoint(pTuple, apiData.gc_15)) return false; break;
            case 16: if (!parsePyDxfPoint(pTuple, apiData.gc_16)) return false; break;

            case 40: if (!parsePyDouble(pTuple, apiData.gc_40)) return false; break;
            case 41: if (!parsePyDouble(pTuple, apiData.gc_41)) return false; break;
            case 42: if (!parsePyDouble(pTuple, apiData.gc_42)) return false; break;
            case 43: if (!parsePyDouble(pTuple, apiData.gc_43)) return false; break;
            case 44: if (!parsePyDouble(pTuple, apiData.gc_44)) return false; break;
            case 45: if (!parsePyDouble(pTuple, apiData.gc_45)) return false; break;

            case 48: {
                PyObject* pValue = PyTuple_GetItem(pTuple, 1);
                if (!PyNumber_Check(pValue)) {
                    PyErr_SetString(PyExc_TypeError, "line width must be a number.");
                    return false;
                }
                int width = static_cast<int>(PyFloat_AsDouble(pValue));
                if (width >= 0) {
                    width *= 100;
                }
                apiData.gc_lineWidth.push_back(width);
                apiData.pen.setWidth(RS2::intToLineWidth(width));
                break;
            }

            case 50: if (!parsePyDouble(pTuple, apiData.gc_50)) return false; break;
            case 51: if (!parsePyDouble(pTuple, apiData.gc_51)) return false; break;
            case 52: if (!parsePyDouble(pTuple, apiData.gc_52)) return false; break;
            case 53: if (!parsePyDouble(pTuple, apiData.gc_53)) return false; break;

            case 62: {
                if (!parsePyInt(pTuple, apiData.gc_62)) return false;
                apiData.pen.setColor(LC_ColorNumbers::numberToColor(apiData.gc_62.back()));
                break;
            }
            case 70: if (!parsePyInt(pTuple, apiData.gc_70)) return false; break;
            case 71: if (!parsePyInt(pTuple, apiData.gc_71)) return false; break;
            case 72: if (!parsePyInt(pTuple, apiData.gc_72)) return false; break;
            case 73: if (!parsePyInt(pTuple, apiData.gc_73)) return false; break;

            case 100: {
                QString sub;
                if (!parsePyString(pTuple, sub)) return false;
                apiData.gc_100.push_back(sub);
                break;
            }
            case 281: if (!parsePyInt(pTuple, apiData.gc_281)) return false; break;
            case 282: if (!parsePyInt(pTuple, apiData.gc_282)) return false; break;
            case 283: if (!parsePyInt(pTuple, apiData.gc_283)) return false; break;
            case 402: if (!parsePyInt(pTuple, apiData.gc_402)) return false; break;
            default:
                break;
        }
    }
    return true;
}
