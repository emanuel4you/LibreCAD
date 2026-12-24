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
#include "librepython.h"

#include <algorithm>
#include <QtWidgets>
#include <QSettings>
#include <QFileDialog>
#include <QApplication>
#include <QMessageBox>
#include "qg_py_commandwidget.h"

LibrePython::LibrePython(QWidget *parent, const QString& fileName)
    : Librepad(parent, tr("LibrePython"), fileName)
{
    enableIDETools();
    m_dock = new QDockWidget(tr("LibrePython"), this);
    m_dock->setObjectName("CmdLine" + editorName());
    m_dock->setAllowedAreas(Qt::BottomDockWidgetArea | Qt::RightDockWidgetArea);
    commandWidget = new QG_Py_CommandWidget(nullptr, m_dock, "Python Ide");
    m_dock->setWidget(commandWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_dock);
    connect(m_dock, &QDockWidget::visibilityChanged, this, &LibrePython::docVisibilityChanged);
    readSettings();
}

void LibrePython::closeEvent(QCloseEvent *event)
{
    writeSettings();
    Librepad::closeEvent(event);
}

void LibrePython::docVisibilityChanged(bool visible)
{
    setCmdWidgetChecked(visible);
}

void LibrePython::run()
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

void LibrePython::loadScript()
{
    QString selfilter = tr("Python Script (*.py)");
    QString fileName = QFileDialog::getOpenFileName(
        this,
        tr("Run file"),
        QApplication::applicationDirPath(),
        tr("Python files (*.py *.pyc);;Python Script (*.py);;Python compiled Script (*.pyc)"),
        &selfilter
    );

    if (!fileName.isEmpty()) {
        commandWidget->runFile(fileName);
    }
}

void LibrePython::cmdDock()
{
    if (m_dock->isHidden()) {
        m_dock->show();
    } else {
        m_dock->hide();
    }
}

void LibrePython::setCommandWidgetHeight(int height)
{
    if (m_dock && !m_dock->isFloating()) {
        resizeDocks({ m_dock }, { std::max(height, 80) }, Qt::Vertical);
    }
}

void LibrePython::writeSettings()
{
    QSettings settings("Librepad", "Librepad");
    settings.beginGroup("CommandWidget");
    if (!m_dock->isFloating() && m_dock->height() >= 80) {
        settings.setValue("librepython/cmdheight", m_dock->height());
    }
    settings.setValue("librepython/hidden", m_dock->isHidden());
    settings.endGroup();
}

void LibrePython::readSettings()
{
    QSettings settings("Librepad", "Librepad");
    settings.beginGroup("CommandWidget");
    const int cmdheight = settings.value("librepython/cmdheight", 150).toInt();
    setCommandWidgetHeight(cmdheight);

    if (settings.contains("librepython/hidden")) {
        const bool isHidden = settings.value("librepython/hidden").toBool();
        setCmdWidgetChecked(!isHidden);
        m_dock->setVisible(!isHidden);
    }
    settings.endGroup();
}

#endif // DEVELOPER
