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

#include "rs_python_gui.h"
#include "rs_python.h"
#include "rs_scriptingapi.h"

void RS_PythonGui::initGet(const char *str, int bit)
{
    RS_SCRIPTINGAPI->initGet(bit, str);
}

void RS_PythonGui::prompt(const char *prompt)
{
    RS_SCRIPTINGAPI->prompt(Py_CommandEdit, prompt);
}

void RS_PythonGui::MessageBox(const char *message)
{
    RS_SCRIPTINGAPI->msgInfo(message);
}

int RS_PythonGui::GetIntDialog(const char *prompt)
{
    return RS_SCRIPTINGAPI->getIntDlg(prompt);
}

double RS_PythonGui::GetDoubleDialog(const char *prompt)
{
    return RS_SCRIPTINGAPI->getDoubleDlg(prompt);
}

char RS_PythonGui::readChar()
{
    return RS_SCRIPTINGAPI->readChar();
}

const char *RS_PythonGui::OpenFileDialog(const char *title, const char *filename, const char *ext)
{
    // thread_local verhindert Dangling Pointer auf temporäres std::string
    static thread_local std::string lastPath;
    lastPath = RS_SCRIPTINGAPI->getFileNameDlg(title, filename, ext);
    return lastPath.c_str();
}

const char *RS_PythonGui::GetStringDialog(const char *prompt)
{
    static thread_local std::string lastStr;
    lastStr = RS_SCRIPTINGAPI->getStrDlg(prompt);
    return lastStr.c_str();
}

PyObject* RS_PythonGui::acadColorDlg(int color, bool by) const
{
    int result = 0;
    if (RS_SCRIPTINGAPI->colorDialog(color, by, result)) {
        return PyLong_FromLong(result);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::acadTrueColorDlg(PyObject *color, bool allowbylayer, PyObject *byColor) const
{
    if (color == Py_None) {
        Py_RETURN_NONE;
    }

    int tcolor = -1, icolor = -1, tbycolor = -1, bycolor = -1;
    int gc = 0, col = 0, result = -1, tresult = -1;

    if (!PyArg_ParseTuple(color, "ii", &gc, &col)) {
        return nullptr; // Exception wurde von PyArg_ParseTuple gesetzt
    }

    if (gc == 52) {
        icolor = col;
    } else if (gc == 402) {
        tcolor = col;
    }

    if (byColor != Py_None) {
        if (!PyArg_ParseTuple(byColor, "ii", &gc, &col)) {
            return nullptr;
        }
        if (gc == 52) {
            bycolor = col;
        } else if (gc == 402) {
            tbycolor = col;
        }
    }

    bool take = RS_SCRIPTINGAPI->trueColorDialog(tresult, result, tcolor, icolor, allowbylayer, tbycolor, bycolor);
    if (take) {
        // Fix: 'return' vor Py_BuildValue!
        if (tresult != -1 && result != -1) {
            return Py_BuildValue("((ii)(ii))", 52, result, 402, tresult);
        }
        if (result != -1) {
            return Py_BuildValue("((ii))", 52, result);
        }
        if (tresult != -1) {
            return Py_BuildValue("((ii))", 402, tresult);
        }
    }

    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getString(bool cr, const char *prompt) const
{
    std::string result;
    if (RS_SCRIPTINGAPI->getString(Py_CommandEdit, cr, prompt, result)) {
        return PyUnicode_FromString(result.c_str());
    }
    Py_RETURN_NONE;
}

RS_Vector RS_PythonGui::getCorner(const char *prompt, const RS_Vector &basePoint) const
{
    return RS_SCRIPTINGAPI->getCorner(Py_CommandEdit, prompt, basePoint);
}

RS_Vector RS_PythonGui::getPoint(const char *prompt, const RS_Vector basePoint) const
{
    return RS_SCRIPTINGAPI->getPoint(Py_CommandEdit, prompt, basePoint);
}

PyObject* RS_PythonGui::getDist(const char *prompt, const RS_Vector &basePoint) const
{
    double distance = 0.0;
    if (RS_SCRIPTINGAPI->getDist(Py_CommandEdit, prompt, basePoint, distance)) {
        return PyFloat_FromDouble(distance);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getInt(const char *prompt) const
{
    int result = 0;
    if (RS_SCRIPTINGAPI->getInteger(Py_CommandEdit, prompt, result)) {
        return PyLong_FromLong(result);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getReal(const char *prompt) const
{
    double result = 0.0;
    if (RS_SCRIPTINGAPI->getReal(Py_CommandEdit, prompt, result)) {
        return PyFloat_FromDouble(result);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getFiled(const char *title, const char *def, const char *ext, int flags) const
{
    std::string filename;
    if (RS_SCRIPTINGAPI->getFiled(title, def, ext, flags, filename)) {
        return PyUnicode_FromString(filename.c_str());
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getAngle(const char *prompt, const RS_Vector &basePoint) const
{
    double radius = 0.0;
    if (RS_SCRIPTINGAPI->getAngle(Py_CommandEdit, prompt, basePoint, radius)) {
        return PyFloat_FromDouble(radius);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getOrient(const char *prompt, const RS_Vector &basePoint) const
{
    double radius = 0.0;
    if (RS_SCRIPTINGAPI->getOrient(Py_CommandEdit, prompt, basePoint, radius)) {
        return PyFloat_FromDouble(radius);
    }
    Py_RETURN_NONE;
}

PyObject* RS_PythonGui::getKword(const char *prompt) const
{
    std::string result;
    if (RS_SCRIPTINGAPI->getKeyword(Py_CommandEdit, prompt, result)) {
        return PyUnicode_FromString(result.c_str());
    }
    Py_RETURN_NONE;
}
