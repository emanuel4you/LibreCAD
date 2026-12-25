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

#include "rs_script.h"

#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>

#include "qc_applicationwindow.h"
#include "qg_actionhandler.h"
#include "rs_graphicview.h"

RS_Script::RS_Script(const QString& name, const QString& path)
    : m_name{name}
    , m_path{path}
{
    if (!m_path.isEmpty()) {
        load(m_path);
    }
}

bool RS_Script::load(const QString& path)
{
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    m_path = path;
    if (m_name.isEmpty()) {
        m_name = QFileInfo(path).completeBaseName();
    }

    m_lines.clear();
    m_currentLine = 0;

    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        // AutoCAD .scr Kommentare beginnen mit ";"
        QString trimmed = line.trimmed();
        if (trimmed.startsWith(';')) {
            continue;
        }
        // Nachgestellte Kommentare abschneiden (außer innerhalb von Anführungszeichen)
        bool inQuotes = false;
        for (int i = 0; i < line.size(); ++i) {
            if (line[i] == '"') {
                inQuotes = !inQuotes;
            } else if (line[i] == ';' && !inQuotes) {
                line = line.left(i);
                break;
            }
        }
        m_lines.append(line.trimmed());
    }
    file.close();
    return true;
}

bool RS_Script::run()
{
    if (m_lines.isEmpty() && !m_path.isEmpty()) {
        if (!load(m_path)) {
            return false;
        }
    }

    auto& appWin = QC_ApplicationWindow::getAppWindow();
    if (!appWin) {
        return false;
    }
    QG_ActionHandler* actionHandler = appWin->getActionHandler();
    if (!actionHandler) {
        return false;
    }

    m_running = true;
    m_paused = false;
    m_stopRequested = false;

    while (m_currentLine < m_lines.size()) {
        if (m_stopRequested || m_paused) {
            break;
        }

        QString cmd = m_lines.at(m_currentLine++);
        const QString upper = cmd.toUpper();

        if (upper == "PAUSE") {
            m_paused = true;
            break;
        }

        if (upper == "RSCRIPT") {
            m_currentLine = 0;
            QEventLoop ev;
            ev.processEvents();
            continue;
        }

        if (upper.startsWith("DELAY")) {
            bool ok = false;
            int ms = cmd.mid(5).trimmed().toInt(&ok);
            if (ok && ms > 0) {
                QElapsedTimer timer;
                timer.start();
                QEventLoop ev;
                while (timer.elapsed() < ms && !m_stopRequested) {
                    ev.processEvents(QEventLoop::AllEvents, 20);
                }
            }
            continue;
        }

        // Führendes "_" (internationale AutoCAD-Befehle wie _LINE, _CIRCLE) entfernen
        if (cmd.startsWith('_')) {
            cmd.remove(0, 1);
        }

        // Leerzeile beendet in AutoCAD den aktuellen Befehl (Enter / Escape)
        if (cmd.isEmpty()) {
            if (RS_GraphicView* gv = appWin->getCurrentGraphicView()) {
                gv->killAllActions();
            }
            continue;
        }

        // Leerzeichen-getrennte Token auf einer Zeile (z. B. "LINE 0,0 100,100 ") nacheinander senden
        if (cmd.contains(' ') && !cmd.startsWith('(')) {
            const QStringList tokens = cmd.split(' ', Qt::SkipEmptyParts);
            for (const QString& tok : tokens) {
                QString cleanTok = tok.startsWith('_') ? tok.mid(1) : tok;
                actionHandler->command(cleanTok);
            }
            if (cmd.endsWith(' ')) {
                if (RS_GraphicView* gv = appWin->getCurrentGraphicView()) {
                    gv->killAllActions();
                }
            }
        } else {
            actionHandler->command(cmd);
        }

        QEventLoop ev;
        ev.processEvents();
    }

    if (!m_paused) {
        m_running = false;
        m_currentLine = 0;
    }

    if (RS_GraphicView* gv = appWin->getCurrentGraphicView()) {
        gv->redraw(RS2::RedrawDrawing);
    }

    return true;
}

void RS_Script::stop()
{
    m_stopRequested = true;
    m_running = false;
    m_paused = false;
    m_currentLine = 0;
}

void RS_Script::pause()
{
    if (m_running) {
        m_paused = true;
    }
}

bool RS_Script::resume()
{
    if (!m_paused) {
        return false;
    }
    m_paused = false;
    return run();
}
