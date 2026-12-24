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

#ifdef DEVELOPER
#define PYBIND11_NO_KEYWORDS
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include "rs_python.h"

#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QJsonArray>
#include <QMessageBox>
#include <QtGlobal>

#include <cassert>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>

QG_Py_CommandEdit *Py_CommandEdit = nullptr;

/**
 * Python module emb (stdout, stderr buffer write)
 */
namespace emb
{

typedef std::function<void(std::string)> stdout_write_type;
typedef std::function<void(std::string)> stderr_write_type;

struct Stdout
{
    PyObject_HEAD
    stdout_write_type write;
};

struct Stderr
{
    PyObject_HEAD
    stderr_write_type write;
};

static void Stdout_dealloc(PyObject* self)
{
    reinterpret_cast<Stdout*>(self)->write.~stdout_write_type();
    Py_TYPE(self)->tp_free(self);
}

static void Stderr_dealloc(PyObject* self)
{
    reinterpret_cast<Stderr*>(self)->write.~stderr_write_type();
    Py_TYPE(self)->tp_free(self);
}

PyObject* Stdout_write(PyObject* self, PyObject* args)
{
    std::size_t written = 0;
    Stdout* selfimpl = reinterpret_cast<Stdout*>(self);
    if (selfimpl->write) {
        const char* data = nullptr;
        if (!PyArg_ParseTuple(args, "s", &data)) {
            return nullptr;
        }
        std::string str(data);
        selfimpl->write(str);
        written = str.size();
    }
    return PyLong_FromSize_t(written);
}

PyObject* Stderr_write(PyObject* self, PyObject* args)
{
    std::size_t written = 0;
    Stderr* selfimpl = reinterpret_cast<Stderr*>(self);
    if (selfimpl->write) {
        const char* data = nullptr;
        if (!PyArg_ParseTuple(args, "s", &data)) {
            return nullptr;
        }
        std::string str(data);
        selfimpl->write(str);
        written = str.size();
    }
    return PyLong_FromSize_t(written);
}

PyObject* Stdout_flush(PyObject* self, PyObject* args)
{
    Q_UNUSED(self);
    Q_UNUSED(args);
    Py_RETURN_NONE;
}

PyObject* Stderr_flush(PyObject* self, PyObject* args)
{
    Q_UNUSED(self);
    Q_UNUSED(args);
    Py_RETURN_NONE;
}

PyMethodDef Stdout_methods[] = {
    {"write", Stdout_write, METH_VARARGS, "sys.stdout.write"},
    {"flush", Stdout_flush, METH_VARARGS, "sys.stdout.flush"},
    {nullptr, nullptr, 0, nullptr}
};

PyMethodDef Stderr_methods[] = {
    {"write", Stderr_write, METH_VARARGS, "sys.stderr.write"},
    {"flush", Stderr_flush, METH_VARARGS, "sys.stderr.flush"},
    {nullptr, nullptr, 0, nullptr}
};

PyTypeObject StdoutType = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    "emb.StdoutType",     /* tp_name */
    sizeof(Stdout),       /* tp_basicsize */
    0,                    /* tp_itemsize */
    Stdout_dealloc,       /* tp_dealloc */
    0,                    /* tp_vectorcall_offset */
    0,                    /* tp_getattr */
    0,                    /* tp_setattr */
    0,                    /* tp_as_async */
    0,                    /* tp_repr */
    0,                    /* tp_as_number */
    0,                    /* tp_as_sequence */
    0,                    /* tp_as_mapping */
    0,                    /* tp_hash  */
    0,                    /* tp_call */
    0,                    /* tp_str */
    0,                    /* tp_getattro */
    0,                    /* tp_setattro */
    0,                    /* tp_as_buffer */
    Py_TPFLAGS_DEFAULT,   /* tp_flags */
    "emb.Stdout objects", /* tp_doc */
    0,                    /* tp_traverse */
    0,                    /* tp_clear */
    0,                    /* tp_richcompare */
    0,                    /* tp_weaklistoffset */
    0,                    /* tp_iter */
    0,                    /* tp_iternext */
    Stdout_methods,       /* tp_methods */
    0,                    /* tp_members */
    0,                    /* tp_getset */
    0,                    /* tp_base */
    0,                    /* tp_dict */
    0,                    /* tp_descr_get */
    0,                    /* tp_descr_set */
    0,                    /* tp_dictoffset */
    0,                    /* tp_init */
    0,                    /* tp_alloc */
    0,                    /* tp_new */
    0,                    /* tp_free */
    0,                    /* tp_is_gc */
    0,                    /* tp_bases */
    0,                    /* tp_mro */
    0,                    /* tp_cache */
    0,                    /* tp_subclasses */
    0,                    /* tp_weaklist */
    0,                    /* tp_del */
    0,                    /* tp_version_tag */
    0,                    /* tp_finalize */
    0,                    /* tp_vectorcall */
#if PY_MINOR_VERSION > 11
    0,                    /* tp_watched */
#endif
};

PyTypeObject StderrType = {
    PyVarObject_HEAD_INIT(nullptr, 0)
    "emb.StderrType",     /* tp_name */
    sizeof(Stderr),       /* tp_basicsize */
    0,                    /* tp_itemsize */
    Stderr_dealloc,       /* tp_dealloc */
    0,                    /* tp_vectorcall_offset */
    0,                    /* tp_getattr */
    0,                    /* tp_setattr */
    0,                    /* tp_as_async */
    0,                    /* tp_repr */
    0,                    /* tp_as_number */
    0,                    /* tp_as_sequence */
    0,                    /* tp_as_mapping */
    0,                    /* tp_hash  */
    0,                    /* tp_call */
    0,                    /* tp_str */
    0,                    /* tp_getattro */
    0,                    /* tp_setattro */
    0,                    /* tp_as_buffer */
    Py_TPFLAGS_DEFAULT,   /* tp_flags */
    "emb.Stderr objects", /* tp_doc */
    0,                    /* tp_traverse */
    0,                    /* tp_clear */
    0,                    /* tp_richcompare */
    0,                    /* tp_weaklistoffset */
    0,                    /* tp_iter */
    0,                    /* tp_iternext */
    Stderr_methods,       /* tp_methods */
    0,                    /* tp_members */
    0,                    /* tp_getset */
    0,                    /* tp_base */
    0,                    /* tp_dict */
    0,                    /* tp_descr_get */
    0,                    /* tp_descr_set */
    0,                    /* tp_dictoffset */
    0,                    /* tp_init */
    0,                    /* tp_alloc */
    0,                    /* tp_new */
    0,                    /* tp_free */
    0,                    /* tp_is_gc */
    0,                    /* tp_bases */
    0,                    /* tp_mro */
    0,                    /* tp_cache */
    0,                    /* tp_subclasses */
    0,                    /* tp_weaklist */
    0,                    /* tp_del */
    0,                    /* tp_version_tag */
    0,                    /* tp_finalize */
    0,                    /* tp_vectorcall */
#if PY_MINOR_VERSION > 11
    0,                    /* tp_watched */
#endif
};

PyModuleDef embmodule = {
    PyModuleDef_HEAD_INIT,
    "emb", nullptr, -1, nullptr, nullptr, nullptr, nullptr, nullptr
};

PyObject* g_stdout = nullptr;
PyObject* g_stdout_saved = nullptr;

PyObject* g_stderr = nullptr;
PyObject* g_stderr_saved = nullptr;

PyMODINIT_FUNC PyInit_emb(void)
{
    g_stdout = nullptr;
    g_stdout_saved = nullptr;
    g_stderr = nullptr;
    g_stderr_saved = nullptr;

    StdoutType.tp_new = PyType_GenericNew;
    if (PyType_Ready(&StdoutType) < 0) {
        return nullptr;
    }

    StderrType.tp_new = PyType_GenericNew;
    if (PyType_Ready(&StderrType) < 0) {
        return nullptr;
    }

    PyObject* m = PyModule_Create(&embmodule);
    if (m) {
        Py_INCREF(&StdoutType);
        PyModule_AddObject(m, "Stdout", reinterpret_cast<PyObject*>(&StdoutType));

        Py_INCREF(&StderrType);
        PyModule_AddObject(m, "Stderr", reinterpret_cast<PyObject*>(&StderrType));
    }
    return m;
}

void set_stdout(stdout_write_type write)
{
    if (!g_stdout) {
        g_stdout_saved = PySys_GetObject("stdout");
        Py_XINCREF(g_stdout_saved);
        g_stdout = StdoutType.tp_new(&StdoutType, nullptr, nullptr);
        new (&reinterpret_cast<Stdout*>(g_stdout)->write) stdout_write_type();
    }
    reinterpret_cast<Stdout*>(g_stdout)->write = std::move(write);
    PySys_SetObject("stdout", g_stdout);
}

void set_stderr(stderr_write_type write)
{
    if (!g_stderr) {
        g_stderr_saved = PySys_GetObject("stderr");
        Py_XINCREF(g_stderr_saved);
        g_stderr = StderrType.tp_new(&StderrType, nullptr, nullptr);
        new (&reinterpret_cast<Stderr*>(g_stderr)->write) stderr_write_type();
    }
    reinterpret_cast<Stderr*>(g_stderr)->write = std::move(write);
    PySys_SetObject("stderr", g_stderr);
}

void reset_stdout()
{
    if (g_stdout_saved) {
        PySys_SetObject("stdout", g_stdout_saved);
        Py_CLEAR(g_stdout_saved);
    }
    Py_CLEAR(g_stdout);
}

void reset_stderr()
{
    if (g_stderr_saved) {
        PySys_SetObject("stderr", g_stderr_saved);
        Py_CLEAR(g_stderr_saved);
    }
    Py_CLEAR(g_stderr);
}

// RAII-Helfer für sauberes Zurücksetzen von stdout/stderr
class CaptureGuard {
public:
    CaptureGuard(std::string* outBuf, std::string* errBuf)
        : m_captureOut(outBuf != nullptr)
        , m_captureErr(errBuf != nullptr)
    {
        if (m_captureOut) {
            set_stdout([outBuf](std::string s) { *outBuf += s; });
        }
        if (m_captureErr) {
            set_stderr([errBuf](std::string s) { *errBuf += s; });
        }
    }

    ~CaptureGuard()
    {
        if (m_captureOut) reset_stdout();
        if (m_captureErr) reset_stderr();
    }

    CaptureGuard(const CaptureGuard&) = delete;
    CaptureGuard& operator=(const CaptureGuard&) = delete;

private:
    bool m_captureOut;
    bool m_captureErr;
};

} // end namespace emb

PyMODINIT_FUNC PyInit__librecad(void);

RS_Python* RS_Python::unique = nullptr;

RS_Python* RS_Python::instance()
{
    if (unique == nullptr) {
        unique = new RS_Python();
    }
    return unique;
}

RS_Python::RS_Python()
{
    qputenv("PYTHONPATH", QByteArray("."));

    PyImport_AppendInittab("_librecad", PyInit__librecad);
    PyImport_AppendInittab("emb", emb::PyInit_emb);

    Py_Initialize();

    addSysPath(QCoreApplication::applicationDirPath());
    addSysPath(".");

    PyObject* modLibrecad = PyImport_ImportModule("_librecad");
    Py_XDECREF(modLibrecad);
    PyObject* modEmb = PyImport_ImportModule("emb");
    Py_XDECREF(modEmb);

    m_pGlobalMain = PyImport_AddModule("__main__");
    PyModule_AddStringConstant(globalMain(), "__file__", "");
    m_pGlobalDict = PyModule_GetDict(globalMain());
    Py_XINCREF(m_pGlobalDict);

    qInfo() << qUtf8Printable(Py_GetVersionString());
}

RS_Python::~RS_Python()
{
    qInfo() << "[RS_Python::~RS_Python] Py_FinalizeEx";
    Py_CLEAR(m_pGlobalDict);
    Py_FinalizeEx();
}

int RS_Python::addSysPath(const QString& path)
{
    PyObject *pSysModule = PyImport_ImportModule("sys");
    if (!pSysModule) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    PyObject *pPyPath = PyObject_GetAttrString(pSysModule, "path");
    Py_DECREF(pSysModule);
    if (!pPyPath) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    PyObject *pFunc = PyObject_GetAttrString(pPyPath, "insert");
    Py_DECREF(pPyPath);
    if (!pFunc) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    PyObject *pRes = PyObject_CallFunction(pFunc, "is", 0, qUtf8Printable(path));
    Py_DECREF(pFunc);
    if (!pRes) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }
    Py_DECREF(pRes);
    return 0;
}

int RS_Python::fflush(const QString& stream)
{
    Q_UNUSED(stream);
    return 0;
}

int RS_Python::runFileCmd(const QString& name, QString& buf_out, QString& buf_err)
{
    if (Py_GlobalDict() == nullptr) {
        qCritical() << "[RS_Python::runFileCmd] cannot load dict of __main__";
        return -1;
    }

    FILE *fp = std::fopen(qUtf8Printable(name), "r");
    if (!fp) {
        buf_err = QObject::tr("Cannot open file: %1").arg(name);
        return -1;
    }

    std::string buffer_err;
    std::string buffer_out;
    int status = 0;

    {
        emb::CaptureGuard guard(&buffer_out, &buffer_err);
        PyObject* pRes = PyRun_File(fp, qUtf8Printable(name), Py_file_input, Py_GlobalDict(), Py_GlobalDict());
        if (!pRes) {
            PyErr_Print();
            PyErr_Clear();
            status = -1;
        } else {
            Py_DECREF(pRes);
        }
    }

    std::fclose(fp);
    buf_out = QString::fromStdString(buffer_out);
    buf_err = QString::fromStdString(buffer_err);
    return status;
}

int RS_Python::runFile(const QString& name)
{
    if (Py_GlobalDict() == nullptr) {
        qCritical() << "[RS_Python::runFile] cannot load dict of __main__";
        return -1;
    }

    FILE *fp = std::fopen(qUtf8Printable(name), "r");
    if (!fp) {
        return -1;
    }

    std::string buffer_err = QObject::tr("File").toStdString() + ": " + name.toStdString() + "\n";
    bool hasError = false;

    {
        emb::CaptureGuard guard(nullptr, &buffer_err);
        PyObject* pRes = PyRun_File(fp, qUtf8Printable(name), Py_file_input, Py_GlobalDict(), Py_GlobalDict());
        if (!pRes || PyErr_Occurred()) {
            PyErr_Print();
            PyErr_Clear();
            hasError = true;
        }
        Py_XDECREF(pRes);
    }

    std::fclose(fp);

    if (hasError) {
        QMessageBox msgBox;
        msgBox.setWindowTitle(QObject::tr("Python Error!"));
        msgBox.setText(QObject::tr("File: %1").arg(name));
        msgBox.setDetailedText(QString::fromStdString(buffer_err));
        msgBox.setIcon(QMessageBox::Critical);
        msgBox.setStyleSheet("QTextEdit{min-height: 240px;} QLabel{min-width: 240px;}");
        msgBox.exec();
        return -1;
    }

    return 0;
}

int RS_Python::runModulFunc(const QString& module, const QString& func)
{
    return runString(module + "." + func + "()");
}

int RS_Python::runString(const QString& str)
{
    int ret = PyRun_SimpleString(qUtf8Printable(str));
    if (PyErr_Occurred()) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }
    return ret;
}

int RS_Python::runCommand(const QString& command, QString& buf_out, QString& buf_err)
{
    if (Py_GlobalDict() == nullptr) {
        qCritical() << "[RS_Python::runCommand] cannot load dict of __main__";
        return -1;
    }

    std::string buffer_err;
    std::string buffer_out;
    int status = 0;

    {
        emb::CaptureGuard guard(&buffer_out, &buffer_err);

        PyCompilerFlags cf = { 0, PY_MINOR_VERSION };
        cf.cf_flags |= PyCF_IGNORE_COOKIE;

        PyObject* pCode = Py_CompileStringFlags(qUtf8Printable(command), "<stdin>", Py_single_input, &cf);
        if (!pCode || PyErr_Occurred()) {
            PyErr_Clear();
            if (PyRun_SimpleString(qUtf8Printable(command)) != 0) {
                PyErr_Print();
                PyErr_Clear();
                status = -1;
            }
        } else {
            PyObject* pRes = PyEval_EvalCode(pCode, Py_GlobalDict(), Py_GlobalDict());
            Py_DECREF(pCode);

            if (!pRes) {
                PyErr_Print();
                PyErr_Clear();
                status = -1;
            } else {
                // Kein zweiter PyRun_SimpleString-Aufruf mehr!
                Py_DECREF(pRes);
            }
        }
    }

    buf_out = QString::fromStdString(buffer_out);
    buf_err = QString::fromStdString(buffer_err);
    return status;
}

int RS_Python::evalString(const QString& command, QString& buf_out, QString& buf_err)
{
    std::string buffer_err;
    std::string buffer_out;
    emb::CaptureGuard guard(&buffer_out, &buffer_err);

    PyObject *pRes = PyRun_String(qUtf8Printable(command), Py_eval_input, Py_GlobalDict(), Py_GlobalDict());
    if (!pRes || PyErr_Occurred()) {
        PyErr_Print();
        PyErr_Clear();
        buf_err = QString::fromStdString(buffer_err);
        return -1;
    }

    if (PyUnicode_Check(pRes)) {
        buf_out = QString::fromUtf8(PyUnicode_AsUTF8(pRes));
        Py_DECREF(pRes);
        return 0;
    }

    if (pRes == Py_None) {
        buf_out = QString::fromStdString(buffer_out);
        Py_DECREF(pRes);
        return 0;
    }

    buf_err = QStringLiteral("TypeError: value is not a String");
    Py_DECREF(pRes);
    return -1;
}

int RS_Python::evalInteger(const QString& command, int& result, QString& buf_err)
{
    std::string buffer_err;
    emb::CaptureGuard guard(nullptr, &buffer_err);

    PyObject *pRes = PyRun_String(qUtf8Printable(command), Py_eval_input, Py_GlobalDict(), Py_GlobalDict());
    if (!pRes || PyErr_Occurred()) {
        PyErr_Print();
        PyErr_Clear();
        buf_err = QString::fromStdString(buffer_err);
        return -1;
    }

    if (PyLong_Check(pRes)) {
        result = static_cast<int>(PyLong_AsLong(pRes));
        Py_DECREF(pRes);
        return 0;
    }

    buf_err = QStringLiteral("TypeError: value is not an Integer");
    Py_DECREF(pRes);
    return -1;
}

int RS_Python::evalFloat(const QString& command, double& result, QString& buf_err)
{
    std::string buffer_err;
    emb::CaptureGuard guard(nullptr, &buffer_err);

    PyObject *pRes = PyRun_String(qUtf8Printable(command), Py_eval_input, Py_GlobalDict(), Py_GlobalDict());
    if (!pRes || PyErr_Occurred()) {
        PyErr_Print();
        PyErr_Clear();
        buf_err = QString::fromStdString(buffer_err);
        return -1;
    }

    if (PyFloat_Check(pRes) || PyLong_Check(pRes)) {
        result = PyFloat_AsDouble(pRes);
        Py_DECREF(pRes);
        return 0;
    }

    buf_err = QStringLiteral("TypeError: value is not a Float");
    Py_DECREF(pRes);
    return -1;
}

int RS_Python::execFileFunc(const QString& file, const QString& func)
{
    PyObject *pModule = PyImport_ImportModule(qUtf8Printable(file));
    if (!pModule) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    PyObject *pFunc = PyObject_GetAttrString(pModule, qUtf8Printable(func));
    Py_DECREF(pModule);
    if (!pFunc) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    if (!PyCallable_Check(pFunc)) {
        Py_DECREF(pFunc);
        return -1;
    }

    PyObject *pValue = PyObject_CallNoArgs(pFunc);
    Py_DECREF(pFunc);
    if (!pValue) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    if (PyLong_Check(pValue)) {
        qInfo() << "[RS_Python::execFileFunc] result of call:" << PyLong_AsLong(pValue);
    }
    Py_DECREF(pValue);
    return 0;
}

int RS_Python::execModuleFunc(const QString& module, const QString& func)
{
    PyObject *pModule = PyImport_ImportModule(qUtf8Printable(module));
    if (!pModule) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    // PyObject_GetAttrString liefert eine New Reference (im Gegensatz zu PyDict_GetItemString!)
    PyObject *pFunc = PyObject_GetAttrString(pModule, qUtf8Printable(func));
    Py_DECREF(pModule);
    if (!pFunc) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    if (!PyCallable_Check(pFunc)) {
        Py_DECREF(pFunc);
        return -1;
    }

    PyObject *pArgs = Py_BuildValue("(ss)", "spam", "eggs");
    PyObject *pValue = PyObject_CallObject(pFunc, pArgs);
    Py_DECREF(pFunc);
    Py_XDECREF(pArgs);

    if (!pValue) {
        PyErr_Print();
        PyErr_Clear();
        return -1;
    }

    if (PyLong_Check(pValue)) {
        qInfo() << "[RS_Python::execModuleFunc] result of call:" << PyLong_AsLong(pValue);
    }
    Py_DECREF(pValue);
    return 0;
}

#endif
