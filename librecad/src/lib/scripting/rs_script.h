/****************************************************************************
**
** This file is part of the LibreCAD project, a 2D CAD program
**
** Copyright (C) 2010 R. van Twisk (librecad@rvt.dds.nl)
** Copyright (C) 2001-2003 RibbonSoft. All rights reserved.
** Copyright (C) 2026 emanuel
**
** This file may be distributed and/or modified under the terms of the
** GNU General Public License version 2 as published by the Free Software
** Foundation and appearing in the file gpl-2.0.txt included in the
** packaging of this file.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
**
** This copyright notice MUST APPEAR in all copies of the script!
**
**********************************************************************/

#ifndef RS_SCRIPT_H
#define RS_SCRIPT_H

#include <QString>
#include <QStringList>

/**
 * AutoCAD-compatible .scr command script loader and runner.
 */
class RS_Script {
public:
    RS_Script() = default;
    RS_Script(const QString& name, const QString& path);

    QString getName() const { return m_name; }
    QString getPath() const { return m_path; }
    const QStringList& getLines() const { return m_lines; }

    bool load(const QString& path);
    bool run();
    void stop();
    void pause();
    bool resume();

    bool isRunning() const { return m_running; }
    bool isPaused() const { return m_paused; }

private:
    QString m_name;
    QString m_path;
    QStringList m_lines;
    int m_currentLine{0};
    bool m_running{false};
    bool m_paused{false};
    bool m_stopRequested{false};
};

#endif
