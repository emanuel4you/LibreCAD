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

#include "rs_lisp.h"

#include <QApplication>
#include <QByteArray>
#include <QDebug>
#include <QJsonArray>
#include <QMessageBox>
#include <QtGlobal>

#include <cassert>
#include <iostream>
#include <sstream>

namespace {

// RAII-Guard: Stellt std::cout und std::cerr auch bei Exceptions garantiert wieder her
class StreamRedirectGuard {
public:
    explicit StreamRedirectGuard(std::ostream& target)
        : m_oldCout(std::cout.rdbuf(target.rdbuf()))
        , m_oldCerr(std::cerr.rdbuf(target.rdbuf()))
    {}

    ~StreamRedirectGuard()
    {
        std::cout.flush();
        std::cerr.flush();
        std::cout.rdbuf(m_oldCout);
        std::cerr.rdbuf(m_oldCerr);
    }

    StreamRedirectGuard(const StreamRedirectGuard&) = delete;
    StreamRedirectGuard& operator=(const StreamRedirectGuard&) = delete;

private:
    std::streambuf* m_oldCout;
    std::streambuf* m_oldCerr;
};

template <typename EvalFunc>
std::string evalWithCapture(EvalFunc&& fn, std::ostringstream& buffer)
{
    StreamRedirectGuard guard(buffer);
    return fn();
}

} // namespace

/**
 * static instance to class RS_Lisp
 */
RS_Lisp* RS_Lisp::unique = nullptr;

RS_Lisp* RS_Lisp::instance()
{
    if (unique == nullptr) {
        unique = new RS_Lisp();
    }
    return unique;
}

/**
 * class RS_Lisp (interpreter)
 */
RS_Lisp::RS_Lisp()
{
    qInfo() << "[RS_Lisp] Initializing:" << Lisp_GetVersionString();
    Lisp_Initialize();
}

RS_Lisp::~RS_Lisp()
{
    qDebug() << "[RS_Lisp::~RS_Lisp] Lisp finalize...";
}

/**
 * Launches the given script.
 */
int RS_Lisp::runFile(const QString& name)
{
    std::ostringstream lispErr;
    lispErr << "\nTraceback (most recent call last):\n "
            << QObject::tr("File").toStdString() << ": " << name.toStdString() << "\n";

    std::string lispValue = evalWithCapture([&]() {
        return Lisp_EvalFile(qUtf8Printable(name));
    }, lispErr);

    if (Lisp_GetError()) {
        Lisp_FreeError();
        lispErr << lispValue;

        QMessageBox msgBox;
        msgBox.setWindowTitle(QObject::tr("Lisp Error!"));
        msgBox.setText(QObject::tr("File: %1").arg(name));
        msgBox.setDetailedText(QString::fromStdString(lispErr.str()));
        msgBox.setIcon(QMessageBox::Critical);
        msgBox.setStyleSheet("QTextEdit{min-height: 240px;} QLabel{min-width: 240px;}");
        msgBox.exec();
        return -1;
    }
    return 0;
}

/**
 * run a simple lisp string
 */
int RS_Lisp::runString(const QString& str)
{
    return LispRun_SimpleString(qUtf8Printable(str));
}

/**
 * run a string from lisp command line
 */
std::string RS_Lisp::runCommand(const QString& command)
{
    std::ostringstream lispOut;
    std::string lispValue = evalWithCapture([&]() {
        return Lisp_EvalString(command.toStdString());
    }, lispOut);

    Lisp_FreeError();
    lispOut << lispValue;

    std::string result = lispOut.str();
    std::cout << result << std::endl;
    return result;
}

/**
 * Launches the given script in command line.
 */
std::string RS_Lisp::runFileCmd(const QString& name)
{
    std::ostringstream lispOut;
    std::string lispValue = evalWithCapture([&]() {
        return Lisp_EvalFile(qUtf8Printable(name));
    }, lispOut);

    lispOut << lispValue;

    if (Lisp_GetError()) {
        Lisp_FreeError();
        std::string errText = QObject::tr("File").toStdString() + ": " + name.toStdString() + "\n" + lispOut.str();
        std::cout << errText << std::endl;
        return errText;
    }

    std::string result = lispOut.str();
    std::cout << result << std::endl;
    return result;
}

#endif // DEVELOPER
