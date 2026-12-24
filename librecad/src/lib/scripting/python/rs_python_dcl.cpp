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
#include "rs_python_dcl.h"
#include "rs_scriptingapi.h"

void RS_PythonDcl::endList()
{
    RS_SCRIPTINGAPI->endList();
}

void RS_PythonDcl::unloadDialog(int id)
{
    RS_SCRIPTINGAPI->unloadDialog(id);
}

void RS_PythonDcl::termDialog()
{
    RS_SCRIPTINGAPI->termDialog();
}

int RS_PythonDcl::loadDialog(const char *filename)
{
    return RS_SCRIPTINGAPI->loadDialog(filename);
}

bool RS_PythonDcl::newDialog(const char *name, int id)
{
    return RS_SCRIPTINGAPI->newDialog(name, id);
}

bool RS_PythonDcl::setTile(const char *key, const char *val)
{
    return RS_SCRIPTINGAPI->setTile(key, val);
}

bool RS_PythonDcl::modeTile(const char *key, int mode)
{
    return RS_SCRIPTINGAPI->modeTile(key, mode);
}

bool RS_PythonDcl::actionTile(const char *id, const char *action)
{
    return RS_SCRIPTINGAPI->actionTile(id, action);
}

bool RS_PythonDcl::clientDataTile(const char *key, const char *data)
{
    return RS_SCRIPTINGAPI->clientDataTile(key, data);
}

int RS_PythonDcl::startDialog()
{
    return RS_SCRIPTINGAPI->startDialog();
}

PyObject* RS_PythonDcl::getTile(const char *key)
{
    std::string result;
    if (RS_SCRIPTINGAPI->getTile(key, result)) {
        return PyUnicode_FromString(result.c_str());
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::doneDialog(int res) const
{
    int x = 0, y = 0;
    if (RS_SCRIPTINGAPI->doneDialog(res, x, y)) {
        return Py_BuildValue("(ii)", x, y);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::getAttr(const char *key, const char *attr) const
{
    std::string result;
    if (RS_SCRIPTINGAPI->getAttr(key, attr, result)) {
        return PyUnicode_FromString(result.c_str());
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::startList(const char *key, int operation, int index)
{
    if (RS_SCRIPTINGAPI->startList(key, operation, index)) {
        return PyUnicode_FromString(key);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::addList(const char *val) const
{
    std::string result;
    if (RS_SCRIPTINGAPI->addList(val, result)) {
        return PyUnicode_FromString(result.c_str());
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::dimxTile(const char *key) const
{
    int x = 0;
    if (RS_SCRIPTINGAPI->dimxTile(key, x)) {
        return PyLong_FromLong(x);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::dimyTile(const char *key) const
{
    int y = 0;
    // Fix: dimyTile statt dimxTile aufrufen
    if (RS_SCRIPTINGAPI->dimyTile(key, y)) {
        return PyLong_FromLong(y);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::fillImage(int x, int y, int width, int height, int color) const
{
    if (RS_SCRIPTINGAPI->fillImage(x, y, width, height, color)) {
        return PyLong_FromLong(color);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::vectorImage(int x1, int y1, int x2, int y2, int color) const
{
    if (RS_SCRIPTINGAPI->vectorImage(x1, y1, x2, y2, color)) {
        return PyLong_FromLong(color);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::pixImage(int x1, int y1, int x2, int y2, const char *path) const
{
    if (RS_SCRIPTINGAPI->pixImage(x1, y1, x2, y2, path)) {
        return PyUnicode_FromString(path);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::slideImage(int x1, int y1, int x2, int y2, const char *path) const
{
    if (RS_SCRIPTINGAPI->slideImage(x1, y1, x2, y2, path)) {
        return PyUnicode_FromString(path);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::textImage(int x1, int y1, int x2, int y2, const char *text, int color) const
{
    if (RS_SCRIPTINGAPI->textImage(x1, y1, x2, y2, text, color)) {
        return PyUnicode_FromString(text);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonDcl::startImage(const char *key) const
{
    if (RS_SCRIPTINGAPI->startImage(key)) {
        return PyUnicode_FromString(key);
    }
    Py_RETURN_NONE;
}

void RS_PythonDcl::endImage()
{
    RS_SCRIPTINGAPI->endImage();
}
