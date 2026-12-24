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

#include "rs_python.h"
#include "qg_py_commandedit.h"

#include <QRegularExpression>
#include <QDebug>

QG_Py_CommandEdit::QG_Py_CommandEdit(QWidget* parent)
    : CommandEdit(parent)
{
    reset();
}

void QG_Py_CommandEdit::reset()
{
    setPrompt(">>> ");
    doProcess(true);
    doProcessLc(false);
    prompt();
    setFocus();
}

void QG_Py_CommandEdit::processInput(QString input)
{
    setCurrent();

    if (!m_doProcess && !m_doProcessLc) {
        m_doProcess = true;
        return;
    }

    if (input.isEmpty()) {
        it = historyList.end();
        emit message("");
        prompt();
        return;
    }

    if (input == "clear" || input == QObject::tr("clear")) {
        emit clearCommandsHistory();
        prompt();
        return;
    }

    if (m_doProcessLc || input.startsWith('_')) {
        if (input.startsWith('_')) {
            input.remove(0, 1);
        }

        static const QRegularExpression regex(R"~(([-\w\.\\]+)\.\.)~");
        input.replace(regex, "@\\1,");

        if (isForeignCommand(input)) {
            if (input.contains(';')) {
                for (const QString& str : input.split(';')) {
                    if (str.contains('\\'))
                        processVariable(str);
                    else
                        emit command(str);
                }
            } else {
                if (input.contains('\\'))
                    processVariable(input);
                else
                    emit command(input);
            }

            historyList.append(input);
            it = historyList.end();
            prompt();
            return;
        }
    }

    QString buffer_out;
    QString buffer_err;

    RS_PYTHON->runCommand(input, buffer_out, buffer_err);
    historyList.append(input);

    it = historyList.end();
    emit message(input);
    qInfo() << qUtf8Printable(input);

    if (!buffer_out.isEmpty()) {
        if (buffer_out.endsWith('\n')) buffer_out.chop(1);
        emit message(buffer_out);
        qInfo() << qUtf8Printable(buffer_out);
    }
    if (!buffer_err.isEmpty()) {
        if (buffer_err.endsWith('\n')) buffer_err.chop(1);
        emit message(buffer_err);
        qInfo() << qUtf8Printable(buffer_err);
    }
    prompt();
}

void QG_Py_CommandEdit::setCurrent()
{
    Py_CommandEdit = this;
}

void QG_Py_CommandEdit::runFile(const QString& path)
{
    setCurrent();
    QString buffer_out;
    QString buffer_err;

    if (!RS_PYTHON->runFileCmd(path, buffer_out, buffer_err)) {
        if (!buffer_out.isEmpty()) {
            if (buffer_out.endsWith('\n')) buffer_out.chop(1);
            emit message(buffer_out);
            qInfo() << qUtf8Printable(buffer_out);
        }
    } else {
        if (!buffer_err.isEmpty()) {
            if (buffer_err.endsWith('\n')) buffer_err.chop(1);
            emit message(buffer_err);
            qInfo() << qUtf8Printable(buffer_err);
        }
    }
}

#endif // DEVELOPER
