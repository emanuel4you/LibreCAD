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
#include "rs_scriptingapi.h"
#include "qg_lsp_commandedit.h"

#include <QRegularExpression>
#include <QDebug>

QG_Lsp_CommandEdit::QG_Lsp_CommandEdit(QWidget* parent)
    : CommandEdit(parent)
{
    reset();
}

void QG_Lsp_CommandEdit::reset()
{
    if (this->dockName() == "Lisp Ide") {
        setPrompt("_$ ");
    } else {
        setPrompt(QObject::tr("Command: "));
    }
    doProcess(true);
    doProcessLc(false);
    prompt();
    setFocus();
}

void QG_Lsp_CommandEdit::processInput(QString input)
{
    setCurrent();

    if (!m_doProcess) {
        m_doProcess = true;
        return;
    }

    if (input.isEmpty()) {
        it = historyList.end();
        emit message("");
        prompt();
        return;
    }

    if (input == "(clear)" || input == QObject::tr("clear")) {
        emit clearCommandsHistory();
        prompt();
        return;
    }

    if (input == "help" || input == "copyright" ||
        input == "credits" || input == "license") {
        input = "(" + input + ")";
    }

    static const QRegularExpression lispRegex(QStringLiteral(R"(^[ \t]*[\[!("'`~:^]|^[ \t]*@[a-zA-Z_-])"));
    if (isAlias(qUtf8Printable(input)) || lispRegex.match(input).hasMatch()) {
        QString buffer_out = QString::fromStdString(RS_LISP->runCommand(input));
        historyList.append(input);
        it = historyList.end();
        prompt();

        emit message(input);
        if (!buffer_out.isEmpty()) {
            if (buffer_out.endsWith('\n')) buffer_out.chop(1);
            emit message(buffer_out);
        }
    } else {
        input = RS_ScriptingApi::translateAcadCommand(input);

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
        }
    }
}

void QG_Lsp_CommandEdit::setCurrent()
{
    Lisp_CommandEdit = this;
}

void QG_Lsp_CommandEdit::runFile(const QString& path)
{
    setCurrent();
    QString out = QString::fromStdString(RS_LISP->runFileCmd(path));
    if (out.endsWith('\n')) out.chop(1);
    emit message(out);
}

#endif // DEVELOPER
