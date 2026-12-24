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

#include "rs_scripting_inputhandle.h"

#include <QCoreApplication>
#include <QEventLoop>

RS_Scripting_InputHandle::RS_Scripting_InputHandle(const QString &prompt, QLineEdit *parent)
    : m_edit(parent)
{
    m_size = prompt.size();
    if (!m_edit) {
        return;
    }

    QEventLoop loop;
    connect(m_edit, &QLineEdit::returnPressed, &loop, &QEventLoop::quit);
    connect(m_edit, &QObject::destroyed, &loop, &QEventLoop::quit);
    if (QCoreApplication::instance()) {
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, &loop, &QEventLoop::quit);
    }
    loop.exec();
}

#endif // DEVELOPER
