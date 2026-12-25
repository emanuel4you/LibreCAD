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

#ifndef RS_PYTHON_CORE_H
#define RS_PYTHON_CORE_H

#ifdef DEVELOPER

#include "Python.h"

#include "rs_entitycontainer.h"

class RS_PythonCore
{
public:
    RS_PythonCore() {}
    ~RS_PythonCore() {}

    void command(PyObject *args);
    bool snvalid(const char *symName, bool allowPipe = false) const;
    int sslength(const char *ss);
    double angle(PyObject *pnt1, PyObject *pnt2) const;
    double distance(PyObject *pnt1, PyObject *pnt2) const;

    PyObject *assoc(int needle, PyObject *args) const;
    PyObject *grdraw(PyObject *start, PyObject *end, int color, int highlight = 0) const;
    PyObject *grvecs(PyObject *vlist, PyObject *trans) const;
    PyObject *grtext(int flag, const char *msg) const;
    PyObject *entlast() const;
    PyObject *entdel(const char *ename) const;
    PyObject *entget(const char *ename, PyObject *apps = Py_None) const;
    bool regapp(const char *appName) const;
    PyObject *getPatternNames() const;
    bool runScript(const char *path) const;
    PyObject *entmake(PyObject *args) const;
    PyObject *entmod(PyObject *args) const;
    PyObject *entnext(const char *ename) const;
    PyObject *entsel(const char *prompt = "") const;
    PyObject *polar(PyObject *pnt, double ang, double dist) const;
    PyObject *ssadd(const char *ename = "", const char *ss = "") const;
    PyObject *ssdel(const char *ename, const char *ss) const;
    PyObject *ssname(const char *ss, unsigned int idx) const;
    PyObject *ssmemb(const char *ename, const char *ss) const;
    PyObject *sssetfirst(PyObject *grips, PyObject *pickset) const;
    PyObject *ssget(PyObject *mode = Py_None, PyObject *filter = Py_None) const;
    PyObject *inters(PyObject *pnt1, PyObject *pnt2, PyObject *pnt3, PyObject *pnt4, PyObject *onseg = Py_True) const;
    PyObject *tblsearch(const char *tableName, const char *symbolName, bool setNext = false) const;
    PyObject *tblnext(const char *tableName, bool rewind = false) const;

    PyObject *getvar(const char *id) const;
    PyObject *setvar(const char *id, PyObject *args) const;

    RS_Document *getDocument() const;
    RS_Graphic *getGraphic() const;
    RS_EntityContainer* getContainer() const;
};

#endif // DEVELOPER

#endif // RS_PYTHON_CORE_H
