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
#include "librelisp.h"

#include <algorithm>
#include <QtWidgets>
#include <QFileDialog>
#include <QApplication>
#include <QMessageBox>
#include <QTemporaryFile>
#include "qg_lsp_commandwidget.h"

LibreLisp::LibreLisp(QWidget *parent, const QString& fileName)
    : Librepad(parent, tr("LibreLisp"), fileName)
{
    enableIDETools();

    m_dock = new QDockWidget(tr("LibreLisp"), this);
    m_dock->setObjectName("CmdLine" + editorName());
    m_dock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::RightDockWidgetArea);
    commandWidget = new QG_Lsp_CommandWidget(nullptr, m_dock, "Lisp Ide");
    commandWidget->setPrompt("_$ ");
    commandWidget->doProcess(true);
    m_dock->setWidget(commandWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_dock);
    connect(m_dock, &QDockWidget::visibilityChanged, this, &LibreLisp::docVisibilityChanged);
    readSettings();
}

void LibreLisp::closeEvent(QCloseEvent *event)
{
    writeSettings();
    Librepad::closeEvent(event);
}

void LibreLisp::docVisibilityChanged(bool visible)
{
    setCmdWidgetChecked(visible);
}

void LibreLisp::run()
{
    QTemporaryFile file;
    if (file.open()) {
        QTextStream stream(&file);
        QString code = toPlainText();
        stream << code;
        if (!code.endsWith('\n')) {
            stream << '\n';
        }
        stream.flush();
        file.close();
        commandWidget->runFile(file.fileName());
        file.remove();
    }
}

void LibreLisp::debug()
{
    if (debugging()) {
        commandWidget->processInput("(debug-eval true)");
    } else {
        commandWidget->processInput("(debug-eval false)");
    }
}

void LibreLisp::trace()
{
    QString fn = debugFunc();
    if (fn.isEmpty()) {
        qDebug() << "[LibreLisp::trace] error! no function";
        return;
    }
    fn.replace('\\', "\\\\").replace('"', "\\\"");
    commandWidget->processInput("(trace \"" + fn + "\")");
    Librepad::trace();
}

void LibreLisp::untrace()
{
    QString fn = debugFunc();
    if (fn.isEmpty()) {
        qDebug() << "[LibreLisp::untrace] error! no function";
        return;
    }
    fn.replace('\\', "\\\\").replace('"', "\\\"");
    commandWidget->processInput("(untrace \"" + fn + "\")");
}

void LibreLisp::loadScript()
{
    QString selfilter = tr("AutoLisp (*.lsp)");
    QString fileName = QFileDialog::getOpenFileName(
        this,
        tr("Run file"),
        QApplication::applicationDirPath(),
        tr("Lisp files (*.lsp *.lisp *.mal);;AutoLisp (*.lsp);;Mal (*.mal)"),
        &selfilter
    );

    if (!fileName.isEmpty()) {
        commandWidget->runFile(fileName);
    }
}

void LibreLisp::cmdDock()
{
    if (m_dock->isHidden()) {
        m_dock->show();
    } else {
        m_dock->hide();
    }
}

void LibreLisp::setCommandWidgetHeight(int height)
{
    if (m_dock && !m_dock->isFloating()) {
        resizeDocks({ m_dock }, { std::max(height, 80) }, Qt::Vertical);
    }
}

void LibreLisp::writeSettings()
{
    QSettings settings("Librepad", "Librepad");
    settings.beginGroup("CommandWidget");
    if (!m_dock->isFloating() && m_dock->height() >= 80) {
        settings.setValue("librelisp/cmdheight", m_dock->height());
    }
    settings.setValue("librelisp/hidden", m_dock->isHidden());
    settings.endGroup();
}

void LibreLisp::readSettings()
{
    QSettings settings("Librepad", "Librepad");
    settings.beginGroup("CommandWidget");
    const int cmdheight = settings.value("librelisp/cmdheight", 150).toInt();
    setCommandWidgetHeight(cmdheight);

    if (settings.contains("librelisp/hidden")) {
        const bool isHidden = settings.value("librelisp/hidden").toBool();
        setCmdWidgetChecked(!isHidden);
        m_dock->setVisible(!isHidden);
    }
    settings.endGroup();
}

#endif // DEVELOPER
