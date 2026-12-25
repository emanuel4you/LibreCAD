#include <set>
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

#include <string>

#include "rs_python.h"
#include "rs_lisp_main.h"

#include "rs_graphicview.h"
#include "rs_scriptingapi.h"
#include "rs_image.h"
#include "lc_linetypenames.h"

#include "rs_scripting_inputhandle.h"
#include "rs_entity.h"
#include "rs_insert.h"
#include "rs_block.h"
#include "rs_entitycontainer.h"
#include "rs_eventhandler.h"
#include "rs_dialogs.h"
#include "rs_settings.h"
#include "rs_filterdxfrw.h"

#include "rs_line.h"
#include "rs_circle.h"
#include "rs_arc.h"
#include "rs_ellipse.h"
#include "rs_point.h"
#include "rs_spline.h"
#include "rs_constructionline.h"
#include "rs_leader.h"
#include "lc_dimarc.h"
#include "lc_dimordinate.h"
#include "lc_splinepoints.h"
#include <map>
#include "lc_linetype.h"
#include "lc_linetypelist.h"
#include "lc_textstyle.h"
#include "lc_textstylelist.h"
#include "lc_dimstyle.h"
#include "lc_dimstyleslist.h"
#include "lc_ucs.h"
#include "lc_ucslist.h"
#include "lc_view.h"
#include "lc_viewslist.h"
#include <QFileInfo>
#include "lc_plot_settings.h"
#include "rs_patternlist.h"
#include "rs_script.h"
#include "lc_wipeout.h"
#include "lc_parabola.h"
#include "lc_hyperbola.h"
#include "rs_hatch.h"
#include "rs_polyline.h"
#include "rs_text.h"
#include "rs_mtext.h"
#include "rs_layer.h"

#include "lc_defaults.h"
#include "lc_undosection.h"
#include "lc_actioncontext.h"
#include "lc_defaultactioncontext.h"

#include "qc_applicationwindow.h"

#include "qg_actionhandler.h"
#include "qg_colordlg.h"

#include "intern/qc_actiongetrad.h"
#include "intern/qc_actiongetdist.h"
#include "intern/qc_actiongetpoint.h"
#include "intern/qc_actiongetcorner.h"
#include "intern/qc_actiongrdraw.h"
#include "intern/qc_actionentsel.h"
#include "intern/qc_actionselectset.h"
#include "intern/qc_actionsingleset.h"

#include <QMessageBox>
#include <QInputDialog>
#include <QFileDialog>
#include <QEventLoop>
#include <QStatusBar>

#include <QFile>
#include <QTextStream>
#include <QRegularExpression>

#include "rs_lisp_lcl.h"
#include "rs_lisp_types.h"
#include "rs_lisp_env.h"

#include <iostream>
#include <sstream>
#include "lc_colornumbers.h"

/**
 * helper function getEntityIdbyName
 */
RS2::EntityType getEntityIdbyName(const QString &name)
{
    RS2::EntityType type = RS2::EntityUnknown;

    for (auto e : entityIds)
    {
       if (name.compare(e.name) == 0)
       {
           type = e.id;
           break;
       }
    }
    return type;
}

/**
 * static instance to class RS_ScriptingApi
 */
RS_ScriptingApi* RS_ScriptingApi::unique = NULL;

RS_ScriptingApi* RS_ScriptingApi::instance() {
    qInfo() << "[RS_ScriptingApi] RS_ScriptingApi::instance requested";
    if (unique == NULL) {
        unique = new RS_ScriptingApi();
    }
    return unique;
}

QString RS_ScriptingApi::translateAcadCommand(const QString &raw)
{
    QString cmd = raw.trimmed();
    if (cmd.isEmpty()) {
        return cmd;
    }

    while (cmd.startsWith('_') || cmd.startsWith('.')) {
        cmd.remove(0, 1);
    }

    static const QRegularExpression pt3dRegex(QStringLiteral("^(@?[+-]?[0-9]*\\.?[0-9]+,[+-]?[0-9]*\\.?[0-9]+),[+-]?[0-9]*\\.?[0-9]+$"));
    auto m3d = pt3dRegex.match(cmd);
    if (m3d.hasMatch()) {
        return m3d.captured(1);
    }

    static const std::map<QString, QString> acadToLc = {
        {"A", "arc"},
        {"AA", "aa"},
        {"AR", "ar"},
        {"ARC", "arc"},
        {"AREA", "aa"},
        {"ARRAY", "ar"},
        {"BHATCH", "ha"},
        {"C", "circle"},
        {"CHA", "chamfer"},
        {"CHAMFER", "chamfer"},
        {"CIRCLE", "circle"},
        {"DAL", "da"},
        {"DAN", "dan"},
        {"DI", "di"},
        {"DIMALIGNED", "da"},
        {"DIMANGULAR", "dan"},
        {"DIMLINEAR", "dr"},
        {"DIST", "di"},
        {"DLI", "dr"},
        {"DT", "text"},
        {"DTEXT", "text"},
        {"EXPLODE", "xp"},
        {"F", "fillet"},
        {"FILLET", "fillet"},
        {"H", "ha"},
        {"HATCH", "ha"},
        {"L", "line"},
        {"LE", "ld"},
        {"LEADER", "ld"},
        {"LINE", "line"},
        {"MI", "mirror"},
        {"MIRROR", "mirror"},
        {"MT", "mtext"},
        {"MTEXT", "mtext"},
        {"O", "offset"},
        {"OFFSET", "offset"},
        {"P", "zp"},
        {"PAN", "zp"},
        {"PLINE", "polyline"},
        {"PO", "point"},
        {"POINT", "point"},
        {"POLYLINE", "polyline"},
        {"RE", "rg"},
        {"REC", "rect"},
        {"RECTANG", "rect"},
        {"RECTANGLE", "rect"},
        {"REDO", "r"},
        {"REDRAW", "rg"},
        {"REGEN", "rg"},
        {"RO", "rotate"},
        {"ROTATE", "rotate"},
        {"SC", "scale"},
        {"SCALE", "scale"},
        {"SPL", "spline"},
        {"SPLINE", "spline"},
        {"T", "text"},
        {"TEXT", "text"},
        {"TR", "trim"},
        {"TRIM", "trim"},
        {"U", "u"},
        {"UNDO", "u"},
        {"X", "xp"},
        {"Z", "za"},
        {"ZOOM", "za"}
    };

    const QString upper = cmd.toUpper();
    auto it = acadToLc.find(upper);
    if (it != acadToLc.end()) {
        return it->second;
    }

    return cmd;
}

void RS_ScriptingApi::command(const QString &rawCmd)
{
    auto& appWin = QC_ApplicationWindow::getAppWindow();
    if (!appWin) {
        return;
    }
    QG_ActionHandler* actionHandler = appWin->getActionHandler();
    RS_GraphicView* gv = getGraphicView();
    if (!actionHandler) {
        return;
    }

    if (rawCmd.isEmpty()) {
        if (gv && gv->hasAction()) {
            if (auto* act = gv->getCurrentAction()) {
                act->trigger();
            }
            gv->killAllActions();
            gv->redraw(RS2::RedrawDrawing);
        }
        return;
    }

    if (rawCmd == "\\") {
        if (gv && gv->hasAction()) {
            auto* pausedAct = gv->getCurrentAction();
            QEventLoop ev;
            while (gv->hasAction() && gv->getCurrentAction() == pausedAct) {
                ev.processEvents(QEventLoop::AllEvents, 20);
            }
        }
        return;
    }

    const QString translated = translateAcadCommand(rawCmd);

    if (translated.compare("SCRIPT", Qt::CaseInsensitive) == 0) {
        std::string filePath;
        if (getFiled("Select Script File", "", "scr", 2, filePath) && !filePath.empty()) {
            runScript(QString::fromStdString(filePath));
        }
        return;
    }
    if (translated.startsWith("SCRIPT ", Qt::CaseInsensitive)) {
        QString path = translated.mid(7).trimmed();
        if (path.startsWith('"') && path.endsWith('"') && path.size() >= 2) {
            path = path.mid(1, path.size() - 2);
        }
        runScript(path);
        return;
    }

    actionHandler->command(translated);

    QEventLoop ev;
    ev.processEvents();
    if (gv) {
        gv->redraw(RS2::RedrawDrawing);
    }
}

void RS_ScriptingApi::prompt(CommandEdit *cmdline, const char *prompt)
{
    if (cmdline)
    {
        cmdline->setPrompt(prompt);
        const std::string result = RS_Scripting_InputHandle::readLine(QObject::tr(prompt), cmdline).toStdString();
        Q_UNUSED(result);
        cmdline->reset();
    }
    else
    {
        msgInfo(qUtf8Printable(QObject::tr(prompt)));
    }
}

void RS_ScriptingApi::initGet(int bit, const char *str)
{
    shadowEnv->set("initget_bit", lcl::integer(bit));
    shadowEnv->set("initget_string", lcl::string(str));
}

void RS_ScriptingApi::help(const QString &tag)
{
    QDir directory(QDir::currentPath());
    QString librebrowser = directory.absoluteFilePath("librebrowser");

    if(QFile::exists(librebrowser))
    {
        if (!tag.isEmpty())
        {
            librebrowser += " '";
            librebrowser += tag;
            librebrowser += "' &";
        }
        system(qUtf8Printable(librebrowser));
    }
    else
    {
        msgInfo("poor Help call 'SOS' :-b");
    }

}

void RS_ScriptingApi::msgInfo(const char *msg)
{
    QMessageBox msgBox;
    msgBox.setWindowTitle("LibreCAD");
    msgBox.setText(msg);
    msgBox.setIcon(QMessageBox::Information);
    msgBox.exec();
}

unsigned int RS_ScriptingApi::getEntityId(const std::string &name)
{
    std::string ename = name.substr(name.find(": ") + 2);
    ename.pop_back();

    return static_cast<unsigned int>(stoi(ename, 0, 16));
}

unsigned int RS_ScriptingApi::getSelectionId(const std::string &name)
{
    return getEntityId(name);
}

int RS_ScriptingApi::getIntDlg(const char *prompt)
{
    return QInputDialog::getInt(NULL,
            "LibreCAD",
            QObject::tr(prompt),
            // , int value = 0, int min = -2147483647, int max = 2147483647, int step = 1, bool *ok = NULL, Qt::WindowFlags flags = Qt::WindowFlags())
            0, -2147483647, 2147483647, 1, NULL, Qt::WindowFlags());
}

double RS_ScriptingApi::getDoubleDlg(const char *prompt)
{
    return QInputDialog::getDouble(NULL,
            "LibreCAD",
            QObject::tr(prompt),
            // double value = 0, double min = -2147483647, double max = 2147483647, int decimals = 1, bool *ok = NULL, Qt::WindowFlags flags = Qt::WindowFlags(), double step = 1)
            0.0, -2147483647.0, 2147483647.0, 1, NULL, Qt::WindowFlags(), 1);
}

std::string RS_ScriptingApi::copyright() const
{
    QFile f(":/readme.md");
    if (!f.open(QFile::ReadOnly | QFile::Text))
    {
        return "";
    }
    QTextStream in(&f);
    return in.readAll().toStdString();
}

std::string RS_ScriptingApi::credits() const
{
    return "Thanks to all the people supporting LibreCAD development. See https://dokuwiki.librecad.org for more information.\n";
}

std::string RS_ScriptingApi::getStrDlg(const char *prompt) const
{
    return QInputDialog::getText(NULL,
            "LibreCAD",
            QObject::tr(prompt),
            //QLineEdit::EchoMode mode = QLineEdit::Normal, const QString &text = QString(), bool *ok = NULL, Qt::WindowFlags flags = Qt::WindowFlags(), Qt::InputMethodHints inputMethodHints = Qt::ImhNone)
            QLineEdit::Normal, "", NULL, Qt::WindowFlags(), Qt::ImhNone).toStdString();
}

std::string RS_ScriptingApi::getFileNameDlg(const char *title, const char *filename, const char *ext) const
{
    return QFileDialog::getOpenFileName(NULL,
                                        QObject::tr(title),
                                        filename,
                                        QObject::tr(ext)).toStdString();
}

std::string RS_ScriptingApi::getEntityName(unsigned int id) const
{
    std::string ename = "<Entity name: ";
    std::stringstream ss;
    ss << std::uppercase << std::hex << id;
    ename += ss.str();
    ename += ">";
    return ename;
}

std::string RS_ScriptingApi::getEntityHndl(unsigned int id) const
{
    std::stringstream ss;
    ss << std::uppercase << std::hex << id;
    std::string hndl = ss.str();
    return hndl;
}

std::string RS_ScriptingApi::getSelectionName(unsigned int id) const
{
    std::string ename = "<Selection set: ";
    std::stringstream ss;
    ss << std::uppercase << std::hex << id;
    ename += ss.str();
    ename += ">";
    return ename;
}

char RS_ScriptingApi::readChar()
{
    return RS_InputDialog::readChar();
}

bool RS_ScriptingApi::getFiled(const char *title, const char *def, const char *ext, int flags, std::string &filename)
{
    QString path = def;
    QString fileExt = "(*.";
    fileExt += ext;
    fileExt += ")";

    if (flags & 1)
    {
        if (flags & 4) {
            path += ".";
            path += ext;
        }

        QFileDialog saveFile;
        if (flags & 32) {
            saveFile.setAcceptMode(QFileDialog::AcceptSave);
            saveFile.setOptions(QFileDialog::DontConfirmOverwrite);
        }
        filename = saveFile.getSaveFileName(NULL, title, path, fileExt).toStdString();

        if (filename.size())
        {
            if (flags & 4) {
                filename += ".";
                filename += ext;
            }
            return true;
        }
    }

    if (flags & 2)
    {
        if (!(flags & 4)) {
            fileExt = "(*.dxf)";
        }
        if (!(flags & 16)) {
            // pfad abschliesen
        }
        if (fileExt.size() == 0) {
            fileExt = "(*)";
        }
        filename = QFileDialog::getOpenFileName(NULL, title, path, fileExt).toStdString();
        if (filename.size())
        {
            return true;
        }
    }

    /*
     * not implemented yet
     *
     * 8 (bit 3) -- If this bit is set and bit 0 is not set, getfiled performs a library
     *  search for the file name entered. If it finds the file and its directory in the library search path,
     *  it strips the path and returns only the file name.
     *  (It does not strip the path name if it finds that a file of the same name is in a different directory.)
     *
     * 64  (bit 6) -- Do not transfer the remote file if the user specifies a URL.
     *
     * 128 (bit 7) -- Do not allow URLs at all.
     *
     */

    return false;
}

RS_Vector RS_ScriptingApi::getCorner(CommandEdit *cmdline, const char *msg, const RS_Vector &basePoint) const
{
    double x=0.0, y=0.0;
    QString prompt = QObject::tr("Enter a point: ");

    if (strcmp(msg, ""))
    {
        prompt = msg;
    }

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return RS_Vector();
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto a = std::make_shared<QC_ActionGetCorner>(ctx);
    if (a)
    {
        QPointF *point = new QPointF;
        QPointF *base;
        bool status = false;

        if (!(prompt.isEmpty()))
        {
            a->setMessage(prompt);
        }

        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(a);

        base = new QPointF(basePoint.x, basePoint.y);
        a->setBasepoint(base);

        QEventLoop ev;

        cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));

        while (!a->isCompleted())
        {
            ev.processEvents ();

            if (!ctx->getGraphicView()->hasAction())
                break;
        }
        if (a->isCompleted() && !a->wasCanceled())
        {
            a->getPoint(point);
            status = true;
        }

        cmdline->reset();

        ctx->getGraphicView()->killAllActions();

        if(status)
        {
            x = point->x();
            y = point->y();
            delete point;
            delete base;

            return RS_Vector(x, y);
        }
        else
        {
            delete point;
            delete base;
        }
    }

    return RS_Vector();
}

RS_Vector RS_ScriptingApi::getPoint(CommandEdit *cmdline, const char *msg, const RS_Vector basePoint) const
{
    double x=0.0, y=0.0, z=0.0;
    QString prompt = QObject::tr("Enter a point: ");

    if (strcmp(msg, ""))
    {
        prompt = msg;
    }

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return RS_Vector();
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto a = std::make_shared<QC_ActionGetPoint>(ctx);
    if (a)
    {
        QPointF *point = new QPointF;
        QPointF *base;
        bool status = false;

        if (!(prompt.isEmpty()))
        {
            a->setMessage(prompt);
        }

        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(a);

        if (basePoint.valid)
        {
            base = new QPointF(basePoint.x, basePoint.y);
            z = basePoint.z;
            a->setBasepoint(base);
        }

        QEventLoop ev;

        cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
        cmdline->doProcessLc(true);

        while (!a->isCompleted())
        {
            ev.processEvents ();
            if (!ctx->getGraphicView()->hasAction())
                break;
        }
        if (a->isCompleted() && !a->wasCanceled())
        {
            a->getPoint(point);
            status = true;
        }

        cmdline->reset();

        ctx->getGraphicView()->killAllActions();

        if(status)
        {
            x = point->x();
            y = point->y();
            delete point;
            if (basePoint.valid)
            {
                delete base;
            }
            return RS_Vector(x, y, z);
        }
        else
        {
            delete point;
            if (basePoint.valid)
            {
                delete base;
            }
        }
    }

    return RS_Vector();
}

bool RS_ScriptingApi::getDist(CommandEdit *cmdline, const char *msg, const RS_Vector &basePoint, double &distance)
{
    QString prompt = msg;
    RS_Vector start = basePoint;
    bool finished = false;

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return false;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    QEventLoop ev;

    if(!start.valid)
    {
        auto startAction = std::make_shared<QC_ActionGetPoint>(ctx);
        if (startAction)
        {
            QPointF *startPoint = new QPointF;
            bool status = false;

            startAction->setMessage(prompt);
            ctx->getGraphicView()->killAllActions();
            cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            ctx->getGraphicView()->setCurrentAction(startAction);

            QObject::connect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetPoint*>(startAction.get()), [cmdline, startAction, prompt, &distance, &finished]
            {
                const QString result = cmdline->text();
                static const QRegularExpression floatRegExpr(QStringLiteral("^[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)$"));
                QRegularExpressionMatch match = floatRegExpr.match(result);

                if (result.isEmpty())
                {
                    startAction->trigger();
                }

                if (match.hasMatch())
                {
                    distance = result.toDouble();
                    startAction->trigger();
                    finished = true;
                }
                else
                {
                    cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
                }
            } );

            while (!startAction->isCompleted())
            {
                ev.processEvents();
                if (!ctx->getGraphicView()->hasAction())
                    break;
            }

            if(finished)
            {
                QObject::disconnect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetPoint*>(startAction.get()), NULL);
                ctx->getGraphicView()->killAllActions();
                cmdline->reset();
                return true;
            }

            if (startAction->isCompleted() && !startAction->wasCanceled())
            {
                startAction->getPoint(startPoint);
                status = true;
            }

            if(status)
            {
                start.x = startPoint->x();
                start.y = startPoint->y();
                delete startPoint;
            }
            else
            {
                cmdline->reset();
                ctx->getGraphicView()->killAllActions();
                delete startPoint;
                return false;
            }
        }
    }

    prompt = QObject::tr("Enter second point: ");
    cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));

    auto endAction = std::make_shared<QC_ActionGetDist>(ctx);

    if (endAction)
    {
        QPointF *base = new QPointF(start.x, start.y);

        ctx->getGraphicView()->setCurrentAction(endAction);
        endAction->setBasepoint(base);

        QObject::connect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetDist*>(endAction.get()), [cmdline, endAction, prompt, &distance, &finished]
        {
            const QString result = cmdline->text();
            static const QRegularExpression floatRegExpr(QStringLiteral("^[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)$"));
            QRegularExpressionMatch match = floatRegExpr.match(result);

            if (result.isEmpty())
            {
                endAction->trigger();
            }

            if (match.hasMatch())
            {
                distance = result.toDouble();
                endAction->trigger();
                finished = true;
            }
            else
            {
                cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            }
        } );

        while (!endAction->isCompleted())
        {
            ev.processEvents();

            if (!ctx->getGraphicView()->hasAction())
            {
                break;
            }
        }

        QObject::disconnect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetDist*>(endAction.get()), NULL);
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->redraw();
        cmdline->reset();
        delete base;

        if(finished)
        {
            return true;
        }

        if (endAction->isCompleted() && !endAction->wasCanceled())
        {
            distance = endAction->getDist();
            return true;
        }
    }

    return false;
}

bool RS_ScriptingApi::getAngle(CommandEdit *cmdline, const char *msg, const RS_Vector &basePoint, double &rad)
{
    if (!getOrient(cmdline, msg, basePoint, rad)) {
        return false;
    }
    if (RS_Graphic* g = getGraphic()) {
        rad += g->getVariableDouble("$ANGBASE", 0.0);
    }
    return true;
}


bool RS_ScriptingApi::getOrient(CommandEdit *cmdline, const char *msg, const RS_Vector &basePoint, double &rad)
{
    QString prompt = msg;
    RS_Vector start = basePoint;
    bool finished = false;
    double distance;

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return false;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    QEventLoop ev;

    if(!start.valid)
    {
        auto startAction = std::make_shared<QC_ActionGetPoint>(ctx);
        if (startAction)
        {
            QPointF *startPoint = new QPointF;
            bool status = false;

            startAction->setMessage(prompt);

            ctx->getGraphicView()->killAllActions();
            cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            ctx->getGraphicView()->setCurrentAction(startAction);

            QObject::connect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetPoint*>(startAction.get()), [cmdline, startAction, prompt, &distance, &finished]
            {
                const QString result = cmdline->text();
                static const QRegularExpression floatRegExpr(QStringLiteral("^[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)$"));
                QRegularExpressionMatch match = floatRegExpr.match(result);

                if (result.isEmpty())
                {
                    startAction->trigger();
                }

                if (match.hasMatch())
                {
                    distance = result.toDouble();
                    startAction->trigger();
                    finished = true;
                }
                else
                {
                    cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
                }
            } );

            while (!startAction->isCompleted())
            {
                ev.processEvents();
                if (!ctx->getGraphicView()->hasAction())
                    break;
            }

            if(finished)
            {
                QObject::disconnect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetPoint*>(startAction.get()), NULL);
                ctx->getGraphicView()->killAllActions();
                cmdline->reset();
                return true;
            }

            if (startAction->isCompleted() && !startAction->wasCanceled())
            {
                startAction->getPoint(startPoint);
                status = true;
            }

            if(status)
            {
                start.x = startPoint->x();
                start.y = startPoint->y();
                delete startPoint;
            }
            else
            {
                cmdline->reset();
                ctx->getGraphicView()->killAllActions();
                delete startPoint;
                return false;
            }
        }
    }

    prompt = QObject::tr("Enter second point: ");
    cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));

    auto endAction = std::make_shared<QC_ActionGetRad>(ctx);
    if (endAction)
    {
        QPointF *base = new QPointF(start.x, start.y);

        ctx->getGraphicView()->setCurrentAction(endAction);
        endAction->setBasepoint(base);

        QObject::connect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetRad*>(endAction.get()), [cmdline, endAction, prompt, &rad, &finished]
        {
            const QString result = cmdline->text();
            static const QRegularExpression floatRegExpr(QStringLiteral("^[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)$"));
            QRegularExpressionMatch match = floatRegExpr.match(result);

            if (result.isEmpty())
            {
                endAction->trigger();
            }

            if (match.hasMatch())
            {
                rad = result.toDouble();
                endAction->trigger();
                finished = true;
            }
            else
            {
                cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            }
        } );

        while (!endAction->isCompleted())
        {
            ev.processEvents();

            if (!ctx->getGraphicView()->hasAction())
            {
                break;
            }
        }

        QObject::disconnect(cmdline, &QLineEdit::returnPressed, static_cast<QC_ActionGetRad*>(endAction.get()), NULL);
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->redraw();
        cmdline->reset();
        delete base;

        if(finished)
        {
            return true;
        }

        if (endAction->isCompleted() && !endAction->wasCanceled())
        {
            rad = endAction->getRad();
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::getReal(CommandEdit *cmdline, const char *msg, double &res)
{
    QString prompt = "Enter a floating point number: ";
    QString result;

    if (strcmp(msg, ""))
    {
        prompt = msg;
    }

    if (cmdline)
    {
        while (1)
        {
            cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            result = RS_Scripting_InputHandle::readLine(QObject::tr(qUtf8Printable(prompt)), cmdline);

            if (result.isEmpty())
            {
                cmdline->reset();
                return false;
            }

            static const QRegularExpression floatRegExpr(QStringLiteral("^[+-]?([0-9]+([.][0-9]*)?|[.][0-9]+)$"));
            QRegularExpressionMatch match = floatRegExpr.match(result);

            if (match.hasMatch())
            {
                res = result.toDouble();
                break;
            }
        }

        cmdline->reset();
        return true;
    }
    else
    {
        res = getDoubleDlg(qUtf8Printable(prompt));
        return true;
    }
    return false;
}

bool RS_ScriptingApi::getInteger(CommandEdit *cmdline, const char *msg, int &res)
{
    QString prompt = "Enter an integer: ";
    QString result;

    if (strcmp(msg, ""))
    {
        prompt = msg;
    }

    if (cmdline)
    {
        while (1)
        {
            cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            result = RS_Scripting_InputHandle::readLine(QObject::tr(qUtf8Printable(prompt)), cmdline);

            if (result.isEmpty())
            {
                cmdline->reset();
                return false;
            }

            static const QRegularExpression intRegExpr(QStringLiteral("^[+-]?[0-9]+|[+-]?0[xX][0-9A-Fa-f]"));
            QRegularExpressionMatch match = intRegExpr.match(result);

            if (match.hasMatch())
            {
                res = result.toInt();
                break;
            }
        }

        cmdline->reset();
        return true;
    }
    else
    {
        res = getIntDlg(qUtf8Printable(prompt));
        return true;
    }
    return false;
}

bool RS_ScriptingApi::getString(CommandEdit *cmdline, bool cr, const char *msg, std::string &res)
{
    QString prompt = "Enter a text: ";
    QString result;

    Q_UNUSED(cr);

    //fixme 'cr' true no return on space input

    if (strcmp(msg, ""))
    {
        prompt = msg;
    }

    if (cmdline)
    {
        while (1)
        {
            cmdline->setPrompt(QObject::tr(qUtf8Printable(prompt)));
            result = RS_Scripting_InputHandle::readLine(QObject::tr(qUtf8Printable(prompt)), cmdline);

            if (result.isEmpty())
            {
                cmdline->reset();
                return false;
            }
            else
            {
                res = qUtf8Printable(result);
                break;
            }

        }

        cmdline->reset();
        return true;
    }
    else
    {
        res = getStrDlg(qUtf8Printable(prompt));
        return true;
    }
    return false;
}

bool RS_ScriptingApi::getKeyword(CommandEdit *cmdline, const char *msg, std::string &res)
{
    const lclInteger* bit = VALUE_CAST(lclInteger, shadowEnv->get("initget_bit"));
    const lclString* pat = VALUE_CAST(lclString, shadowEnv->get("initget_string"));

    std::vector<std::string> StringList;
    std::string del = " ";
    std::string pattern = pat->value();

    auto pos = pattern.find(del);
    while (pos != std::string::npos)
    {
        StringList.push_back(pattern.substr(0, pos));
        pattern.erase(0, pos + del.length());
        pos = pattern.find(del);
    }
    StringList.push_back(pattern);

    if (cmdline)
    {
        while (1)
        {
            cmdline->setPrompt(QObject::tr(msg));
            res = RS_Scripting_InputHandle::readLine(QObject::tr(msg), cmdline).toStdString();

            for (auto &it : StringList) {
                if (it == res)
                {
                    cmdline->reset();
                    return true;
                }
            }

            if ((bit->value() & 1) != 1)
            {
                cmdline->reset();
                return false;
            }
        }

        cmdline->reset();
    }
    else
    {
        while (1) {
            res = getStrDlg(qUtf8Printable(QObject::tr(msg)));

            for (auto &it : StringList) {
                if (it == res)
                {
                    return true;
                }
            }
            if ((bit->value() & 1) != 1)
            {
                return false;
            }
        }
    }
    return false;
}

bool RS_ScriptingApi::colorDialog(int color, bool by, int &res)
{
    return QG_ColorDlg::getIndexColor(res, NULL, color, by);
}

bool RS_ScriptingApi::trueColorDialog(int &tres, int &res, int tcolor, int color, bool by, int tbycolor, int bycolor)
{
    return QG_ColorDlg::getTrueColor(tres, res, NULL, tcolor, color, by, tbycolor, bycolor);
}

bool RS_ScriptingApi::getSelection(unsigned int &id)
{
    if (getGraphicView() == nullptr || getGraphic() == nullptr) {
        return false;
    }

    std::vector<unsigned int> ssget;
    bool status = false;
    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();
    auto actionSelect = std::make_shared<QC_ActionSelectSet>(ctx);

    if (actionSelect) {
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(actionSelect);

        QEventLoop ev;
        while (!actionSelect->isCompleted()) {
            ev.processEvents();
            if (!ctx->getGraphicView()->hasAction()) {
                break;
            }
        }

        if (actionSelect->isCompleted() && !actionSelect->wasCanceled()) {
            actionSelect->getSelected(ssget);
            status = true;
        }
        ctx->getGraphicView()->killAllActions();
    }

    if (!status || ssget.empty()) {
        return false;
    }

    lclValueVec* items = new lclValueVec(ssget.size());
    for (size_t i = 0; i < ssget.size(); i++) {
        (*items)[i] = lcl::integer(ssget[i]);
    }

    id = getNewSelectionId();
    shadowEnv->set(getSelectionName(id), lcl::list(items));
    return true;
}


bool RS_ScriptingApi::getSingleSelection(std::vector<unsigned int> &selection_set)
{
    qDebug() << "[RS_ScriptingApi::getSingleSelection] start";
    bool status = false;

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return false;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto actionSelect = std::make_shared<QC_ActionSingleSet>(ctx);
    if (actionSelect)
    {
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(actionSelect);

        QEventLoop ev;
        while (!actionSelect->isCompleted())
        {

            ev.processEvents();
            if (!ctx->getGraphicView()->hasAction())
            {
                break;
            }
        }
    }

    if (actionSelect->isCompleted())
    {
        actionSelect->getSelected(selection_set);
        status = true;
    }

    ctx->getGraphicView()->killAllActions();

    int length = selection_set.size();
    if (length == 0)
    {
        return false;
    }

    qDebug() << "[RS_ScriptingApi::getSingleSelection] status:" << status;
    return status;
}

bool RS_ScriptingApi::filterByData(RS_Entity *entity, const RS_ScriptingApiData &apiData)
{
    bool matchedAny = false;

    if (!apiData.etype.isEmpty()) {
        if (entity->rtti() != getEntityIdbyName(apiData.etype)) return false;
        matchedAny = true;
    }

    if (!apiData.layer.isEmpty()) {
        if (!entity->getLayer() || entity->getLayer()->getName() != apiData.layer) return false;
        matchedAny = true;
    }

    if (!apiData.gc_lineWidth.empty()) {
        if (entity->getPen(false).getWidth() != apiData.pen.getWidth()) return false;
        matchedAny = true;
    }

    if (!apiData.linetype.isEmpty()) {
        if (entity->getPen(false).getLineType() != apiData.pen.getLineType()) return false;
        matchedAny = true;
    }

    if (!apiData.gc_62.empty()) {
        int exact_rgb = -1;
        if (LC_ColorNumbers::colorToNumber(entity->getPen(false).getColor(), &exact_rgb) != apiData.gc_62.front()) {
            return false;
        }
        matchedAny = true;
    }

    if (!apiData.gc_402.empty()) {
        int exact_rgb = -1;
        LC_ColorNumbers::colorToNumber(entity->getPen(false).getColor(), &exact_rgb);
        if (exact_rgb != apiData.gc_402.front()) return false;
        matchedAny = true;
    }

    return matchedAny;
}


bool RS_ScriptingApi::getSelectionByData(const RS_ScriptingApiData &apiData, std::vector<unsigned int> &selection_set)
{
    RS_EntityContainer* entityContainer = getContainer();

    if(entityContainer && entityContainer->count())
    {
        for (auto e: *entityContainer)
        {
            if(filterByData(e, apiData))
            {
                selection_set.push_back(e->getId());
            }
        }

        return true;
    }

    return false;
}

bool RS_ScriptingApi::selectAll(std::vector<unsigned int> &selection_set)
{
    RS_EntityContainer* entityContainer = getContainer();

    if(entityContainer && entityContainer->count())
    {
        for (auto e: *entityContainer)
        {
            selection_set.push_back(e->getId());
        }

        return true;
    }

    return false;
}

bool RS_ScriptingApi::entdel(unsigned int id)
{
    RS_Document* doc = getDocument();
    RS_GraphicView* graphicView = getGraphicView();
    RS_EntityContainer* entityContainer = getContainer();
    LC_UndoSection undo(doc, graphicView->getViewPort());

    if(entityContainer)
    {
        for (auto e: *entityContainer) {
            if (e->getId() == id)
            {
                doc->unselect(e);
                e->changeDeleteState();
                undo.addUndoable(e);
                graphicView->redraw(RS2::RedrawDrawing);
                return true;
            }
        }
    }

    return false;
}

unsigned int RS_ScriptingApi::entlast()
{
    RS_EntityContainer* entityContainer = getContainer();
    unsigned int id = 0;

    if(entityContainer && entityContainer->count())
    {
        for (auto e: *entityContainer)
        {
            switch(e->rtti())
            {
            case RS2::EntityContainer:
                qDebug() << "[entlast] rtti: RS2::EntityContainer";
                break;
            case RS2::EntityBlock:
                qDebug() << "[entlast] rtti: RS2::EntityBlock";
                break;
            case RS2::EntityFontChar:
                qDebug() << "[entlast] rtti: RS2::EntityFontChar";
                break;
            case RS2::EntityInsert:
                qDebug() << "[entlast] rtti: RS2::EntityInsert";
                break;
            case RS2::EntityGraphic:
                qDebug() << "[entlast] rtti: RS2::EntityGraphic";
                break;
            case RS2::EntityPoint:
                qDebug() << "[entlast] rtti: RS2::EntityPoint";
                break;
            case RS2::EntityLine:
                qDebug() << "[entlast] rtti: RS2::EntityLine";
                break;
            case RS2::EntityPolyline:
                qDebug() << "[entlast] rtti: RS2::EntityPolyline";
                break;
            case RS2::EntityVertex:
                qDebug() << "[entlast] rtti: RS2::EntityVertex";
                break;
            case RS2::EntityArc:
                qDebug() << "[entlast] rtti: RS2::EntityArc";
                break;
            case RS2::EntityCircle:
                qDebug() << "[entlast] rtti: RS2::EntityCircle";
                break;
            case RS2::EntityEllipse:
                qDebug() << "[entlast] rtti: RS2::EntityEllipse";
                break;
            case RS2::EntityHyperbola:
                qDebug() << "[entlast] rtti: RS2::EntityHyperbola";
                break;
            case RS2::EntitySolid:
                qDebug() << "[entlast] rtti: RS2::EntitySolid";
                break;
            case RS2::EntityConstructionLine:
                qDebug() << "[entlast] rtti: RS2::EntityConstructionLine";
                break;
            case RS2::EntityMText:
                qDebug() << "[entlast] rtti: RS2::EntityMText";
                break;
            case RS2::EntityText:
                qDebug() << "[entlast] rtti: RS2::EntityText";
                break;
            case RS2::EntityDimAligned:
                qDebug() << "[entlast] rtti: RS2::EntityDimAligned";
                break;
            case RS2::EntityDimLinear:
                qDebug() << "[entlast] rtti: RS2::EntityDimLinear";
                break;
            case RS2::EntityDimRadial:
                qDebug() << "[entlast] rtti: RS2::EntityDimRadial";
                break;
            case RS2::EntityDimDiametric:
                qDebug() << "[entlast] rtti: RS2::EntityDimDiametric";
                break;
            case RS2::EntityDimAngular:
                qDebug() << "[entlast] rtti: RS2::EntityDimAngular";
                break;
            case RS2::EntityDimArc:
                qDebug() << "[entlast] rtti: RS2::EntityDimArc";
                break;
            case RS2::EntityDimLeader:
                qDebug() << "[entlast] rtti: RS2::EntityDimLeader";
                break;
            case RS2::EntityHatch:
                qDebug() << "[entlast] rtti: RS2::EntityHatch";
                break;
            case RS2::EntityImage:
                qDebug() << "[entlast] rtti: RS2::EntityImage";
                break;
            case RS2::EntitySpline:
                qDebug() << "[entlast] rtti: RS2::EntitySpline";
                break;
            case RS2::EntitySplinePoints:
                qDebug() << "[entlast] rtti: RS2::EntitySplinePoints";
                break;
            case RS2::EntityParabola:
                qDebug() << "[entlast] rtti: RS2::EntityParabola";
                break;
            case RS2::EntityOverlayBox:
                qDebug() << "[entlast] rtti: RS2::EntityOverlayBox";
                break;
            case RS2::EntityPreview:
                qDebug() << "[entlast] rtti: RS2::EntityPreview";
                break;
            case RS2::EntityPattern:
                qDebug() << "[entlast] rtti: RS2::EntityPattern";
                break;
            case RS2::EntityOverlayLine:
                qDebug() << "[entlast] rtti: RS2::EntityOverlayLine";
                break;
            case RS2::EntityRefPoint:
                qDebug() << "[entlast] rtti: RS2::EntityRefPoint";
                break;
            case RS2::EntityRefLine:
                qDebug() << "[entlast] rtti: RS2::EntityRefLine";
                break;
            case RS2::EntityRefConstructionLine:
                qDebug() << "[entlast] rtti: RS2::EntityRefConstructionLine";
                break;
            case RS2::EntityRefArc:
                qDebug() << "[entlast] rtti: RS2::EntityRefArc";
                break;
            case RS2::EntityRefCircle:
                qDebug() << "[entlast] rtti: RS2::EntityRefCircle";
                break;
            case RS2::EntityRefEllipse:
                qDebug() << "[entlast] rtti: RS2::EntityRefEllipse";
                break;

            default:
                qDebug() << "[entlast] rtti: RS2::EntityUnknown";
                break;
            }

            qDebug() << "[entlast] id:" << e->getId();
            qDebug() << "[entlast] Flags:" << e->getFlags();
            qDebug() << "[entlast] -----------------------------";

            if (e->getFlags() == 2 && e->getId() > id)
            {
                id = e->getId();
            }
        }
    }
    return id;
}

unsigned int RS_ScriptingApi::entnext(unsigned int current)
{
    RS_EntityContainer* entityContainer = getContainer();
    unsigned int maxId = 0;
    unsigned int id = 0;

    if(entityContainer && entityContainer->count())
    {
        for (auto e: *entityContainer)
        {
            if (e->getFlags() == 2 && maxId < e->getId())
            {
                maxId = e->getId();
            }
        }
        id = maxId;

        if (current == 0)
        {
            for (auto e: *entityContainer)
            {
                if (e->getFlags() == 2 && e->getId() < id)
                {
                    id = e->getId();
                }
            }
            return id <= maxId ? id : 0;
        }
        else
        {
            for (auto e: *entityContainer)
            {
                if (e->getFlags() == 2 && e->getId() > current)
                {
                    if (id > e->getId())
                    {
                        id = e->getId();
                    }
                }
            }
            return id > current ? id : 0;
        }
    }

    return 0;
}

unsigned int RS_ScriptingApi::sslength(const std::string &name)
{
    unsigned int result = 0;
    lclValuePtr value = shadowEnv->get(name);

    if (value)
    {
        const lclList* list = DYNAMIC_CAST(lclList, value);
        if (!list || (list->count() == 0)) {
            return result;
        }
        result = static_cast<unsigned int>(list->count());
    }

    return result;
}

bool RS_ScriptingApi::ssname(unsigned int ss, unsigned int idx, unsigned int &id)
{
    lclValuePtr value = shadowEnv->get(getSelectionName(ss));

    if (value)
    {
        const lclList* list = DYNAMIC_CAST(lclList, value);

        if (!list || list->count() == 0)
        {
            return false;
        }

        if (static_cast<int>(idx) < list->count())
        {
            const lclInteger *idVal = VALUE_CAST(lclInteger, list->item(idx));
            id = idVal->value();
            return true;
        }
    }

    return false;
}

bool RS_ScriptingApi::ssadd(unsigned int id, unsigned int ss, unsigned int &newss)
{
    if (ss+id == 0)
    {
        newss = RS_SCRIPTINGAPI->getNewSelectionId();
        shadowEnv->set(RS_SCRIPTINGAPI->getSelectionName(newss), lcl::list(new lclValueVec(0)));
        return true;
    }
    else
    {
        // check db for entity or nil

        lclValuePtr value = shadowEnv->get(getSelectionName(ss));

        if (value)
        {
            const lclList* list = DYNAMIC_CAST(lclList, value);

            if (!list)
            {
                return false;
            }

            lclValueVec* items = new lclValueVec(list->count());
            std::copy(list->begin(), list->end(), items->begin());
            items->push_back(lcl::integer(id));

            shadowEnv->set(RS_SCRIPTINGAPI->getSelectionName(ss), lcl::list(items));
            newss = ss;

            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::ssdel(unsigned int id, unsigned int ss)
{
    bool found = false;
    lclValuePtr value = shadowEnv->get(getSelectionName(ss));
    if (value) {
        const lclList* list = DYNAMIC_CAST(lclList, value);
        if (!list || list->isEmpty()) {
            return false;
        }

        lclValueVec* items = new lclValueVec();
        items->reserve(list->count());
        for (auto it = list->begin(), end = list->end(); it != end; ++it) {
            const lclInteger *idVal = DYNAMIC_CAST(lclInteger, *it);
            const unsigned int curr = idVal->value();
            if (curr == id) {
                found = true;
            } else {
                items->push_back(lcl::integer(curr));
            }
        }

        if (found) {
            shadowEnv->set(getSelectionName(ss), lcl::list(items));
            return true;
        }
        delete items;
    }
    return false;
}


bool RS_ScriptingApi::entsel(CommandEdit *cmdline, const QString &prompt, unsigned long &id, RS_Vector &point)
{
    QString prom = "Select object: ";

    if (!prompt.isEmpty())
    {
        prom = prompt;
    }

    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return false;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto a = std::make_shared<QC_ActionEntSel>(ctx);
    if (a)
    {
        a->setMessage(prom);
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(a);

        QEventLoop ev;

        cmdline->setPrompt(QObject::tr(qUtf8Printable(prom)));

        while (!a->isCompleted())
        {
            ev.processEvents ();
            if (!ctx->getGraphicView()->hasAction())
                break;
        }

        cmdline->reset();

        if (a->isCompleted())
        {
            ctx->getGraphicView()->killAllActions();

            if (a->wasCanceled())
            {
                return false;
            }

            point.x = a->getPoint().x;
            point.y = a->getPoint().y;
            point.z = a->getPoint().z;
            id = static_cast<unsigned long>(a->getEntityId());

            return true;
        }
    }

    ctx->getGraphicView()->killAllActions();
    return false;
}

int RS_ScriptingApi::loadDialog(const char *filename)
{
    std::string path = filename;
    const std::filesystem::path p(path.c_str());
    if (!p.has_extension()) {
        path += ".dcl";
    }
    if (!std::filesystem::exists(path.c_str())) {
        return -1;
    }

    lclValuePtr dcl = loadDcl(path);
    const lclGui *container = VALUE_CAST(lclGui, dcl);

    if (dcl) {
        int uniq = container->value().dialog_Id;
        dclEnv->set(STRF("#builtin-gui(%d)", uniq), dcl);
        dclEnv->set("load_dialog_id", lcl::integer(uniq));
        return uniq;
    }
    return -1;
}

bool RS_ScriptingApi::newDialog(const char *name, int id)
{
    const lclGui* gui = DYNAMIC_CAST(lclGui, dclEnv->get(STRF("#builtin-gui(%d)", id)));
    if (!gui || !gui->value().tiles) {
        return false;
    }

    for (const auto& item : *gui->value().tiles) {
        const lclGui* dlg = DYNAMIC_CAST(lclGui, item);
        if (dlg && dlg->value().name == name) {
            openTile(dlg);
            return true;
        }
    }
    return false;
}

int RS_ScriptingApi::startDialog()
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return -1;
    }

    for (auto& tile : dclTiles) {
        if (tile->value().id == DIALOG && tile->value().dialog_Id == dialogId->value()) {
            const lclDialog* dlg = static_cast<const lclDialog*>(tile);
            dlg->dialog()->show();
            dlg->dialog()->setFixedSize(dlg->dialog()->geometry().width(),
                                        dlg->dialog()->geometry().height());

            std::string focusKey = noQuotes(tile->value().initial_focus);
            if (!focusKey.empty()) {
                for (auto& child : dclTiles) {
                    if (child->value().dialog_Id == dialogId->value() &&
                        noQuotes(child->value().key) == focusKey)
                    {
                        switch (child->value().id) {
                            case BUTTON:       static_cast<const lclButton*>(child)->button()->setFocus(); break;
                            case EDIT_BOX:     static_cast<const lclEdit*>(child)->edit()->setFocus(); break;
                            case IMAGE_BUTTON: static_cast<const lclImageButton*>(child)->button()->setFocus(); break;
                            case LIST_BOX:     static_cast<const lclListBox*>(child)->list()->setFocus(); break;
                            case POPUP_LIST:   static_cast<const lclPopupList*>(child)->list()->setFocus(); break;
                            case RADIO_BUTTON: static_cast<const lclRadioButton*>(child)->button()->setFocus(); break;
                            case SCROLL:       static_cast<const lclScrollBar*>(child)->slider()->setFocus(); break;
                            case SLIDER:       static_cast<const lclSlider*>(child)->slider()->setFocus(); break;
                            case DIAL:         static_cast<const lclDial*>(child)->slider()->setFocus(); break;
                            case TOGGLE:       static_cast<const lclToggle*>(child)->toggle()->setFocus(); break;
                            case TAB:          static_cast<const lclWidget*>(child)->widget()->setFocus(); break;
                            default: break;
                        }
                        break;
                    }
                }
            }
            return dlg->dialog()->exec();
        }
    }
    return -1;
}

void RS_ScriptingApi::unloadDialog(int id)
{
    for (int i = static_cast<int>(dclTiles.size()) - 1; i >= 0; --i) {
        if (dclTiles[i]->value().dialog_Id == id) {
            if (dclTiles[i]->value().id == DIALOG) {
                const lclDialog* dlg = static_cast<const lclDialog*>(dclTiles[i]);
                dlg->dialog()->close();
            }
            dclTiles.erase(dclTiles.begin() + i);
        }
    }

    dclEnv->set(STRF("#builtin-gui(%d)", id), lcl::nilValue());
    dclEnv->set("load_dialog_id", lcl::nilValue());
}

void RS_ScriptingApi::termDialog()
{
    for (int i = static_cast<int>(dclTiles.size()) - 1; i >= 0; --i) {
        if (dclTiles[i]->value().id == DIALOG) {
            const lclDialog* dlg = static_cast<const lclDialog*>(dclTiles[i]);
            dlg->dialog()->done(0);
            dlg->dialog()->deleteLater();
            dclEnv->set(STRF("#builtin-gui(%d)", dclTiles[i]->value().dialog_Id), lcl::nilValue());
        }
    }
    dclTiles.clear();
    dclEnv->set("load_dialog_id", lcl::nilValue());
}

bool RS_ScriptingApi::doneDialog(int res, int &x, int &y)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }

    for (auto& tile : dclTiles) {
        if (tile->value().id == DIALOG && tile->value().dialog_Id == dialogId->value()) {
            const lclDialog* dlg = static_cast<const lclDialog*>(tile);
            const lclInteger *dlg_result = VALUE_CAST(lclInteger, dclEnv->get(std::to_string(dialogId->value()) + "_dcl_result"));

            int result = dlg_result ? dlg_result->value() : -1;
            if (res > 1) {
                result = res;
            }

            dlg->dialog()->done(result);
            x = dlg->dialog()->x();
            y = dlg->dialog()->y();
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::setTile(const char *key, const char *val)
{
    static const QRegularExpression intRegExpr(QStringLiteral("^[-+]?\\d+$"));
    QRegularExpressionMatch match = intRegExpr.match(val);

    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }

    for (auto& tile : dclTiles) {
        if (tile->value().dialog_Id != dialogId->value()) {
            continue;
        }
        if (noQuotes(tile->value().key) == key) {
            switch (tile->value().id) {
                case EDIT_BOX:
                    static_cast<const lclEdit*>(tile)->edit()->setText(val);
                    break;
                case TEXT:
                case ERRTILE:
                    static_cast<const lclLabel*>(tile)->label()->setText(val);
                    break;
                case BUTTON:
                    static_cast<const lclButton*>(tile)->button()->setText(val);
                    break;
                case RADIO_BUTTON:
                    static_cast<const lclRadioButton*>(tile)->button()->setText(val);
                    break;
                case TOGGLE: {
                    auto* tb = static_cast<const lclToggle*>(tile)->toggle();
                    if (std::string("0") == val) tb->setChecked(false);
                    else if (std::string("1") == val) tb->setChecked(true);
                    break;
                }
                case OK_CANCEL_HELP_ERRTILE:
                    static_cast<const lclOkCancelHelpErrtile*>(tile)->errtile()->setText(val);
                    break;
                case DIAL:
                    if (match.hasMatch()) static_cast<const lclDial*>(tile)->slider()->setValue(std::atoi(val));
                    break;
                case SCROLL:
                    if (match.hasMatch()) static_cast<const lclScrollBar*>(tile)->slider()->setValue(std::atoi(val));
                    break;
                case SLIDER:
                    if (match.hasMatch()) static_cast<const lclSlider*>(tile)->slider()->setValue(std::atoi(val));
                    break;
                case LIST_BOX: {
                    auto* lw = static_cast<const lclListBox*>(tile)->list();
                    lw->clearSelection();
                    const QStringList parts = QString(val).split(' ', Qt::SkipEmptyParts);
                    for (const QString& part : parts) {
                        bool ok = false;
                        int row = part.toInt(&ok);
                        if (ok && row >= 0 && row < lw->count()) {
                            lw->item(row)->setSelected(true);
                            lw->setCurrentRow(row);
                        }
                    }
                    break;
                }
                case POPUP_LIST: {
                    bool ok = false;
                    int idx = QString(val).toInt(&ok);
                    auto* cb = static_cast<const lclPopupList*>(tile)->list();
                    if (ok && idx >= 0 && idx < cb->count()) {
                        cb->setCurrentIndex(idx);
                    }
                    break;
                }
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::actionTile(const char *id, const char *action)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }
    dclEnv->set(std::to_string(dialogId->value()) + "_" + id, lcl::string(action));
    return true;
}


bool RS_ScriptingApi::addLayer(const char *name, const RS_Pen &pen, int state)
{
    RS_Graphic* graphic = getGraphic();
    RS_LayerList* layerList = graphic->getLayerList();
    QString layer_name = name;
    QString newLayerName;

    if (NULL != layerList) {
        newLayerName = layer_name;

        QString sBaseLayerName( layer_name);
        QString sNumLayerName;
        int nlen {1};
        int i {0};
        static const QRegularExpression re(QStringLiteral("^(.*\\D+|)(\\d*)$"));
        QRegularExpressionMatch match(re.match(layer_name));
        if (match.hasMatch()) {
            sBaseLayerName = match.captured(1);
            if( 1 < match.lastCapturedIndex()) {
                sNumLayerName = match.captured(2);
                nlen = sNumLayerName.length();
                i = sNumLayerName.toInt();
            }
        }

        while (layerList->find(newLayerName)) {
            newLayerName = QString("%1%2").arg(sBaseLayerName).arg( ++i, nlen, 10, QChar('0'));
        }

        RS_Layer *l = new RS_Layer(newLayerName);
        l->setPen(pen);

        if(state & 1)
        {
            l->freeze(true);
        }

        if(state & 2)
        {
            l->freeze(true);
        }

        if(state & 4)
        {
            l->lock(true);
        }

        graphic->addLayer(l);
        return true;
    }

    return false;
}

void RS_ScriptingApi::addLine(const RS_Vector &start, const RS_Vector &end, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Line *line  = new RS_Line(container, start, end);

    line->setPen(pen);
    container->addEntity(line);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(line);
}

void RS_ScriptingApi::addCircle(const RS_Vector &pnt, double rad, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Circle *circle = new RS_Circle(container, RS_CircleData(pnt, rad));

    circle->setPen(pen);
    container->addEntity(circle);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(circle);
}

void RS_ScriptingApi::addArc(const RS_Vector &pnt, double rad, double ang1, double ang2, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Arc *arc = new RS_Arc(container, RS_ArcData(pnt, rad, ang1, ang2, false));
    arc->setPen(pen);
    container->addEntity(arc);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(arc);
}

void RS_ScriptingApi::addBlock(const RS_InsertData &data, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Insert *block = new RS_Insert(container, data);
    block->setPen(pen);
    container->addEntity(block);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(block);
}

void RS_ScriptingApi::addEllipse(const RS_Vector &center, const RS_Vector &majorP, double rad, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_EllipseData data;
    data.center = center;
    data.majorP = majorP;
    data.ratio = rad;
    RS_Ellipse *ellipse = new RS_Ellipse(container, data);
    ellipse->setPen(pen);
    container->addEntity(ellipse);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(ellipse);
}

void RS_ScriptingApi::addPoint(const RS_Vector &pnt, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Point *point = new RS_Point(container, RS_PointData(pnt));
    point->setPen(pen);
    container->addEntity(point);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(point);
}

void RS_ScriptingApi::addLwPolyline(const std::vector<Plug_VertexData> &points, bool closed, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_PolylineData data;

    if(closed)
    {
        data.setFlag(RS2::FlagClosed);
    }

    RS_Polyline *polyline = new RS_Polyline(container, data);

    for(auto const& pt: points){
        polyline->addVertex(RS_Vector(pt.point.x(), pt.point.y()), pt.bulge);
    }

    polyline->setPen(pen);
    container->addEntity(polyline);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(polyline);
}

void RS_ScriptingApi::addText(const RS_Vector &pnt, double height, double width, double angle, int valign, int halign, int generation, const QString &txt, const QString &style, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();

    RS_TextData::VAlign val = static_cast <RS_TextData::VAlign>(valign);
    RS_TextData::HAlign hal = static_cast <RS_TextData::HAlign>(halign);

    RS_TextData::TextGeneration tGen;
    switch (generation) {
    case 2:
        tGen = RS_TextData::Backward;
        break;
    case 4:
        tGen = RS_TextData::UpsideDown;
        break;
    default:
        tGen = RS_TextData::None;
        break;
    }

    RS_TextData data(pnt, pnt, height, width, val, hal, tGen, txt, style, angle, RS2::Update);

    RS_Text* text = new RS_Text(container, data);
    text->setPen(pen);
    container->addEntity(text);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(text);
}

void RS_ScriptingApi::addMText(const RS_Vector &pnt, double height, double width, double angle, int spacing, int direction, int attach, const QString &txt, const QString &style, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_MTextData::MTextDrawingDirection dir;

    switch (direction) {
    case 1:
        dir = RS_MTextData::LeftToRight;
        break;
    case 2:
        dir = RS_MTextData::RightToLeft;
        break;
    case 3:
        dir = RS_MTextData::TopToBottom;
        break;
    case 5:
        dir = RS_MTextData::ByStyle;
        break;
    default:
        dir = RS_MTextData::ByStyle;
        break;
    }

    RS_MTextData data(pnt, height, width, RS_MTextData::VATop, RS_MTextData::HALeft, dir, spacing == 2 ? RS_MTextData::Exact : RS_MTextData::AtLeast, 0.0, txt, style, angle, RS2::Update);

    RS_MText* mtext = new RS_MText(container, data);
    mtext->setPen(pen);
    mtext->setAlignment(attach);
    container->addEntity(mtext);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(mtext);
}

void RS_ScriptingApi::addSolid(const RS_SolidData &data, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Solid *solid = new RS_Solid(container, data);
    solid->setPen(pen);
    container->addEntity(solid);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(solid);
}

void RS_ScriptingApi::addSpline(const RS_SplineData data, const std::vector<RS_Vector> &points, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_Spline* spline = new RS_Spline(container, data);

    int count = points.size();

    for (int i = 0; i < count; i++) {
        RS_Vector point = points.at(i);
        spline->addControlPoint(point);
    }
    spline->update();
    spline->setPen(pen);
    container->addEntity(spline);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(spline);
}

void RS_ScriptingApi::addDimAligned(const RS_DimensionData &data, const RS_DimAlignedData &edata, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_DimAligned *dim = new RS_DimAligned(container, data, edata);
    dim->updateDim(true);
    dim->setPen(pen);
    container->addEntity(dim);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(dim);
}

void RS_ScriptingApi::addDimAngular(const RS_DimensionData &data, const RS_DimAngularData &edata, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_DimAngular *dim = new RS_DimAngular(container, data, edata);
    dim->updateDim(true);
    dim->setPen(pen);
    container->addEntity(dim);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(dim);
}

void RS_ScriptingApi::addDimDiametric(const RS_DimensionData &data, const RS_DimDiametricData &edata, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_DimDiametric *dim = new RS_DimDiametric(container, data, edata);
    dim->updateDim(true);
    dim->setPen(pen);
    container->addEntity(dim);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(dim);
}

void RS_ScriptingApi::addDimLinear(const RS_DimensionData &data, const RS_DimLinearData &edata, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_DimLinear *dim = new RS_DimLinear(container, data, edata);
    dim->updateDim(true);
    dim->setPen(pen);
    container->addEntity(dim);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(dim);
}

void RS_ScriptingApi::addDimRadial(const RS_DimensionData &data, const RS_DimRadialData &edata, const RS_Pen &pen)
{
    RS_EntityContainer* container = getContainer();
    RS_DimRadial *dim = new RS_DimRadial(container, data, edata);
    dim->updateDim(true);
    dim->setPen(pen);
    container->addEntity(dim);

    LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
    undo.addUndoable(dim);
}

void RS_ScriptingApi::grdraw(const RS_Vector &start, const RS_Vector &end, int color, bool highlight)
{
    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto a = std::make_shared<QC_ActionGrDraw>(ctx);
    if (a)
    {
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(a);

        a->drawLine(start, end, color, highlight);
        QEventLoop ev;

        while (a->getStatus() > -1)
        {
            ev.processEvents ();
            if (!ctx->getGraphicView()->hasAction())
                break;
        }
    }
}

void RS_ScriptingApi::grvecs(const std::vector<grdraw_line_t> &lines)
{
    if (getGraphicView() == NULL || getGraphic() == NULL){
        qDebug() << "graphicView == NULL";
        return;
    }

    auto ctx = QC_ApplicationWindow::getAppWindow()->getActionContext();

    auto a = std::make_shared<QC_ActionGrDraw>(ctx);
    if (a)
    {
        ctx->getGraphicView()->killAllActions();
        ctx->getGraphicView()->setCurrentAction(a);

        for (unsigned i = 0; i < lines.size(); i++)
        {
            a->drawLine(lines.at(i).start, lines.at(i).end, lines.at(i).color, lines.at(i).highlight);
        }

        QEventLoop ev;

        while (a->getStatus() > -1)
        {
            ev.processEvents ();
            if (!ctx->getGraphicView()->hasAction())
                break;
        }
    }
}

bool RS_ScriptingApi::grtext(int flag, const char *msg)
{
    if (flag == -1)
    {
        QC_ApplicationWindow::getAppWindow()->statusBar()->showMessage(msg);
        return true;
    }
    return false;
}

bool RS_ScriptingApi::entmake(const RS_ScriptingApiData &apiData)
{
    RS_Graphic* graphic = getGraphic();
    if (!graphic) {
        return false;
    }

    if (apiData.etype == "LAYER" && !apiData.layer.isEmpty()) {
        return addLayer(qUtf8Printable(apiData.layer), apiData.pen, apiData.gc_70.empty() ? 0 : apiData.gc_70.front());
    }
    else if (apiData.etype == "LINE" && !apiData.gc_10.empty() && !apiData.gc_11.empty()) {
        addLine(apiData.gc_10.front(), apiData.gc_11.front(), apiData.pen);
    }
    else if (apiData.etype == "CIRCLE" && !apiData.gc_10.empty() && !apiData.gc_40.empty()) {
        addCircle(apiData.gc_10.front(), apiData.gc_40.front(), apiData.pen);
    }
    else if (apiData.etype == "ARC" && !apiData.gc_10.empty() && !apiData.gc_40.empty() && !apiData.gc_50.empty() && !apiData.gc_51.empty()) {
        addArc(apiData.gc_10.front(), apiData.gc_40.front(), apiData.gc_50.front(), apiData.gc_51.front(), apiData.pen);
    }
    else if (apiData.etype == "ELLIPSE" && !apiData.gc_10.empty() && !apiData.gc_11.empty() && !apiData.gc_40.empty()) {
        addEllipse(apiData.gc_10.front(), apiData.gc_11.front(), apiData.gc_40.front(), apiData.pen);
    }
    else if (apiData.etype == "POINT" && !apiData.gc_10.empty()) {
        addPoint(apiData.gc_10.front(), apiData.pen);
    }
    else if (apiData.etype == "LWPOLYLINE" && !apiData.gc_10.empty()) {
        std::vector<Plug_VertexData> vertex;
        vertex.reserve(apiData.gc_10.size());
        bool hasBulge = (apiData.gc_42.size() == apiData.gc_10.size());
        for (size_t i = 0; i < apiData.gc_10.size(); i++) {
            vertex.emplace_back(QPointF(apiData.gc_10[i].x, apiData.gc_10[i].y), hasBulge ? apiData.gc_42[i] : 0.0);
        }
        addLwPolyline(vertex, apiData.gc_70.empty() ? false : (apiData.gc_70.front() & 1), apiData.pen);
    }
    else if (apiData.etype == "MTEXT" && !apiData.gc_10.empty()) {
        double height = apiData.gc_40.empty() ? 0.0 : apiData.gc_40.front();
        double width  = apiData.gc_41.empty() ? 100.0 : apiData.gc_41.front();
        double angle  = apiData.gc_50.empty() ? 0.0 : apiData.gc_50.front();

        addMText(apiData.gc_10.front(), height, width, angle,
                 apiData.gc_73.empty() ? 0 : apiData.gc_73.front(),
                 apiData.gc_72.empty() ? 0 : apiData.gc_72.front(),
                 apiData.gc_71.empty() ? 0 : apiData.gc_71.front(),
                 apiData.text,
                 apiData.style.isEmpty() ? "STANDARD" : apiData.style,
                 apiData.pen);
    }
    else if (apiData.etype == "TEXT" && !apiData.gc_10.empty()) {
        double height = apiData.gc_40.empty() ? 0.0 : apiData.gc_40.front();
        double width  = apiData.gc_41.empty() ? 1.0 : apiData.gc_41.front();
        double angle  = apiData.gc_50.empty() ? 0.0 : apiData.gc_50.front();

        addText(apiData.gc_10.front(), height, width, angle,
                apiData.gc_73.empty() ? 0 : apiData.gc_73.front(),
                apiData.gc_72.empty() ? 0 : apiData.gc_72.front(),
                apiData.gc_71.empty() ? 0 : apiData.gc_71.front(),
                apiData.text,
                apiData.style.isEmpty() ? "STANDARD" : apiData.style,
                apiData.pen);
    }
    else if (apiData.etype == "SOLID" && !apiData.gc_10.empty() && !apiData.gc_11.empty() && !apiData.gc_12.empty()) {
        if (!apiData.gc_13.empty()) {
            RS_SolidData data(apiData.gc_10.front(), apiData.gc_11.front(), apiData.gc_12.front(), apiData.gc_13.front());
            addSolid(data, apiData.pen);
        } else {
            RS_SolidData data(apiData.gc_10.front(), apiData.gc_11.front(), apiData.gc_12.front());
            addSolid(data, apiData.pen);
        }
    }
    else if (apiData.etype == "XLINE" && !apiData.gc_10.empty() && !apiData.gc_11.empty()) {
        RS_Vector p1 = apiData.gc_10.front();
        RS_Vector dir = apiData.gc_11.front();
        RS_Vector p2 = (dir.magnitude() > 1e-12) ? (p1 + dir) : (p1 + RS_Vector(1.0, 0.0));
        RS_EntityContainer* container = getContainer();
        auto* xline = new RS_ConstructionLine(container, RS_ConstructionLineData(p1, p2));
        xline->setPen(apiData.pen);
        container->addEntity(xline);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(xline);
    }
    else if (apiData.etype == "LEADER" && apiData.gc_10.size() >= 2) {
        RS_EntityContainer* container = getContainer();
        bool arrow = apiData.gc_71.empty() ? true : (apiData.gc_71.front() != 0);
        RS_LeaderData ld(arrow, apiData.style.isEmpty() ? QStringLiteral("Standard") : apiData.style);
        ld.isStraignt = apiData.gc_72.empty() ? true : (apiData.gc_72.front() == 0);
        auto* leader = new RS_Leader(container, ld);
        for (const auto& pt : apiData.gc_10) {
            leader->addVertex(pt);
        }
        leader->setPen(apiData.pen);
        container->addEntity(leader);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(leader);
    }
    else if (apiData.etype == "ARC_DIMENSION" && !apiData.gc_10.empty() && !apiData.gc_13.empty() && !apiData.gc_14.empty() && !apiData.gc_15.empty()) {
        RS_EntityContainer* container = getContainer();
        RS_Vector middleOfText = apiData.gc_11.empty() ? RS_Vector() : apiData.gc_11.front();
        double angle = apiData.gc_53.empty() ? 0.0 : apiData.gc_53.front();
        QString style = !apiData.block.isEmpty() ? apiData.block : (apiData.style.isEmpty() ? QStringLiteral("Standard") : apiData.style);
        auto* dimStyle = new LC_DimStyle();
        RS_DimensionData data(apiData.gc_10.front(), middleOfText,
                              RS_MTextData::VAMiddle, RS_MTextData::HACenter,
                              RS_MTextData::AtLeast, 1.0,
                              apiData.text, style, angle, 0.0, true, dimStyle, false, false);
        RS_Vector center = apiData.gc_15.front();
        double rad = center.distanceTo(apiData.gc_13.front());
        double a1 = center.angleTo(apiData.gc_13.front());
        double a2 = center.angleTo(apiData.gc_14.front());
        double arcLen = rad * std::abs(a2 - a1);
        LC_DimArcData arcData(rad, arcLen, center, apiData.gc_14.front(), apiData.gc_13.front());
        if (!apiData.gc_70.empty()) arcData.arcSymbol = apiData.gc_70.front();
        if (!apiData.gc_71.empty()) arcData.isPartial = (apiData.gc_71.front() != 0);
        auto* dim = new LC_DimArc(container, data, arcData);
        dim->updateDim(true);
        dim->setPen(apiData.pen);
        container->addEntity(dim);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(dim);
    }
    else if (apiData.etype == "SPLINE" && apiData.gc_10.empty() && apiData.gc_11.size() >= 2) {
        RS_EntityContainer* container = getContainer();
        bool closed = !apiData.gc_70.empty() && (apiData.gc_70.front() & 1);
        LC_SplinePointsData spData(closed, false);
        spData.splinePoints = apiData.gc_11;
        auto* sp = new LC_SplinePoints(container, spData);
        sp->update();
        sp->setPen(apiData.pen);
        container->addEntity(sp);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(sp);
    }
    else if (apiData.etype == "SPLINE" && !apiData.gc_10.empty()) {
        bool closed = !apiData.gc_70.empty() && (apiData.gc_70.front() & 1);
        int splineDegree = apiData.gc_71.empty() ? 0 : apiData.gc_71.front();
        int count = static_cast<int>(apiData.gc_10.size());

        bool enoughPoints = true;
        if (splineDegree == 1) enoughPoints = count > 2;
        else if (splineDegree == 2 || splineDegree == 3) enoughPoints = count > 3;

        if (count > 2 && enoughPoints) {
            RS_SplineData data(splineDegree, closed);
            addSpline(data, apiData.gc_10, apiData.pen);
        } else {
            return false;
        }
    }
    else if (apiData.etype == "DIMENSION" && !apiData.gc_100.empty() && !apiData.gc_10.empty()) {
        RS_Vector middleOfText = apiData.gc_11.empty() ? RS_Vector() : apiData.gc_11.front();
        RS_MTextData::MTextLineSpacingStyle lineSpacingStyle =
            (!apiData.gc_72.empty() && apiData.gc_72.front() == 2) ? RS_MTextData::Exact : RS_MTextData::AtLeast;
        double lineSpacingFactor = apiData.gc_41.empty() ? 1.0 : apiData.gc_41.front();
        double angle = apiData.gc_53.empty() ? 0.0 : apiData.gc_53.front();
        QString text = apiData.text;
        QString style = !apiData.block.isEmpty() ? apiData.block : QStringLiteral("Standard");

        auto* dimStyle = new LC_DimStyle();
        RS_DimensionData data(apiData.gc_10.front(), middleOfText,
                              RS_MTextData::VAMiddle, RS_MTextData::HACenter,
                              lineSpacingStyle, lineSpacingFactor,
                              text, style, angle, 0.0, true, dimStyle, false, false);

        // Subclass-Name steht als letztes Element in gc_100
        const QString subType = apiData.gc_100.back().toUpper();

        if (subType == "ACDBROTATEDDIMENSION") {
            if (apiData.gc_13.empty() || apiData.gc_14.empty()) { delete dimStyle; return false; }
            double dimAngle = apiData.gc_50.empty() ? 0.0 : apiData.gc_50.front();
            double oblique  = apiData.gc_52.empty() ? 0.0 : apiData.gc_52.front();
            addDimLinear(data, RS_DimLinearData(apiData.gc_13.front(), apiData.gc_14.front(), dimAngle, oblique), apiData.pen);
        }
        else if (subType == "ACDBALIGNEDDIMENSION") {
            if (apiData.gc_13.empty() || apiData.gc_14.empty()) { delete dimStyle; return false; }
            addDimAligned(data, RS_DimAlignedData(apiData.gc_13.front(), apiData.gc_14.front()), apiData.pen);
        }
        else if (subType == "ACDB3POINTANGULARDIMENSION") {
            if (apiData.gc_13.empty() || apiData.gc_14.empty() || apiData.gc_15.empty() || apiData.gc_16.empty()) {
                delete dimStyle;
                return false;
            }
            addDimAngular(data, RS_DimAngularData(apiData.gc_13.front(), apiData.gc_14.front(), apiData.gc_15.front(), apiData.gc_16.front()), apiData.pen);
        }
        else if (subType == "ACDBRADIALDIMENSION") {
            if (apiData.gc_40.empty() || apiData.gc_15.empty()) { delete dimStyle; return false; }
            addDimRadial(data, RS_DimRadialData(apiData.gc_15.front(), apiData.gc_40.front()), apiData.pen);
        }
        else if (subType == "ACDBDIAMETRICDIMENSION") {
            if (apiData.gc_40.empty() || apiData.gc_15.empty()) { delete dimStyle; return false; }
            addDimDiametric(data, RS_DimDiametricData(apiData.gc_15.front(), apiData.gc_40.front()), apiData.pen);
        }
        else if (subType == "ACDBORDINATEDIMENSION") {
            if (apiData.gc_13.empty() || apiData.gc_14.empty()) { delete dimStyle; return false; }
            bool isX = !apiData.gc_70.empty() && ((apiData.gc_70.front() & 64) != 0);
            RS_EntityContainer* container = getContainer();
            auto* dim = new LC_DimOrdinate(container, data, LC_DimOrdinateData(apiData.gc_13.front(), apiData.gc_14.front(), isX));
            dim->updateDim(true);
            dim->setPen(apiData.pen);
            container->addEntity(dim);
            LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
            undo.addUndoable(dim);
        }
        else {
            delete dimStyle;
            return false;
        }
    }
    else if (apiData.etype == "WIPEOUT" && (apiData.gc_14.size() >= 3 || apiData.gc_10.size() >= 3)) {
        RS_EntityContainer* container = getContainer();
        const auto& verts = !apiData.gc_14.empty() ? apiData.gc_14 : apiData.gc_10;
        auto* wipeout = new LC_Wipeout(container, LC_WipeoutData(verts));
        wipeout->setPen(apiData.pen);
        container->addEntity(wipeout);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(wipeout);
    }
    else if (apiData.etype == "PARABOLA" && apiData.gc_10.size() >= 3) {
        RS_EntityContainer* container = getContainer();
        LC_ParabolaData pData({apiData.gc_10[0], apiData.gc_10[1], apiData.gc_10[2]});
        if (!pData.isValid()) {
            return false;
        }
        auto* parabola = new LC_Parabola(container, pData);
        parabola->setPen(apiData.pen);
        container->addEntity(parabola);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(parabola);
    }
    else if (apiData.etype == "HYPERBOLA" && !apiData.gc_10.empty() && !apiData.gc_11.empty() && !apiData.gc_40.empty()) {
        RS_EntityContainer* container = getContainer();
        double a1 = apiData.gc_41.empty() ? -1.0 : apiData.gc_41.front();
        double a2 = apiData.gc_42.empty() ?  1.0 : apiData.gc_42.front();
        LC_HyperbolaData hData(apiData.gc_10.front(), apiData.gc_11.front(), apiData.gc_40.front(), a1, a2, false);
        if (!hData.isValid()) {
            return false;
        }
        auto* hyperbola = new LC_Hyperbola(container, hData);
        hyperbola->setPen(apiData.pen);
        container->addEntity(hyperbola);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(hyperbola);
    }
    else if (apiData.etype == "HATCH" && apiData.gc_10.size() >= 3) {
        RS_EntityContainer* container = getContainer();
        bool solid = apiData.gc_70.empty() ? true : ((apiData.gc_70.front() & 1) != 0);
        double scale = apiData.gc_41.empty() ? 1.0 : apiData.gc_41.front();
        double angle = apiData.gc_52.empty() ? 0.0 : apiData.gc_52.front();
        QString pattern = apiData.block.isEmpty() ? QStringLiteral("SOLID") : apiData.block;

        auto* hatch = new RS_Hatch(container, RS_HatchData(solid, scale, angle, pattern));
        hatch->setPen(apiData.pen);

        auto* loop = new RS_EntityContainer(hatch);
        loop->setPen(RS_Pen(RS2::FlagInvalid));
        const auto& pts = apiData.gc_10;
        for (size_t i = 0; i < pts.size(); ++i) {
            const RS_Vector& p1 = pts[i];
            const RS_Vector& p2 = pts[(i + 1) % pts.size()];
            loop->addEntity(new RS_Line(loop, p1, p2));
        }
        hatch->addEntity(loop);
        hatch->update();

        container->addEntity(hatch);
        LC_UndoSection undo(getDocument(), getGraphicView()->getViewPort());
        undo.addUndoable(hatch);
    }
    else if (apiData.etype == "INSERT" && !apiData.gc_10.empty() && !apiData.block.isEmpty()) {
        RS_Vector scaleFactor(
            apiData.gc_41.empty() ? 1.0 : apiData.gc_41.front(),
            apiData.gc_42.empty() ? 1.0 : apiData.gc_42.front(),
            apiData.gc_43.empty() ? 1.0 : apiData.gc_43.front()
        );
        RS_Vector spacing(
            apiData.gc_44.empty() ? 0.0 : apiData.gc_44.front(),
            apiData.gc_45.empty() ? 0.0 : apiData.gc_45.front()
        );
        double angle = apiData.gc_50.empty() ? 0.0 : apiData.gc_50.front();
        int cols = apiData.gc_70.empty() ? 1 : apiData.gc_70.front();
        int rows = apiData.gc_71.empty() ? 1 : apiData.gc_71.front();

        RS_InsertData data(apiData.block, apiData.gc_10.front(), scaleFactor, angle, cols, rows, spacing, nullptr, RS2::Update);
        addBlock(data, apiData.pen);
    }
    else {
        return false;
    }

    if (!apiData.xdata.empty()) {
        if (RS_Entity* created = getContainer()->lastEntity()) {
            created->setDrwExtData(apiData.xdata);
        }
    }

    if (RS_GraphicView* v = getGraphicView()) {
        v->redraw();
    }
    return true;
}

bool RS_ScriptingApi::entmod(RS_Entity *entity, const RS_ScriptingApiData &apiData)
{
    if (!entity) {
        return false;
    }

    switch (entity->rtti())
    {
        case RS2::EntityPoint: {
            if (!apiData.gc_10.empty()) {
                static_cast<RS_Point*>(entity)->setPos(apiData.gc_10.front());
            }
            break;
        }
        case RS2::EntityLine: {
            auto* l = static_cast<RS_Line*>(entity);
            if (!apiData.gc_10.empty()) l->setStartpoint(apiData.gc_10.front());
            if (!apiData.gc_11.empty()) l->setEndpoint(apiData.gc_11.front());
            break;
        }
        case RS2::EntityConstructionLine: {
            auto* xl = static_cast<RS_ConstructionLine*>(entity);
            RS_Vector p1 = apiData.gc_10.empty() ? xl->getPoint1() : apiData.gc_10.front();
            xl->move(p1 - xl->getPoint1());
            break;
        }
        case RS2::EntityArc: {
            auto* a = static_cast<RS_Arc*>(entity);
            if (!apiData.gc_10.empty()) a->setCenter(apiData.gc_10.front());
            if (!apiData.gc_40.empty()) a->setRadius(apiData.gc_40.front());
            if (!apiData.gc_50.empty()) a->setAngle1(apiData.gc_50.front());
            if (!apiData.gc_51.empty()) a->setAngle2(apiData.gc_51.front());
            break;
        }
        case RS2::EntityCircle: {
            auto* c = static_cast<RS_Circle*>(entity);
            if (!apiData.gc_10.empty()) c->setCenter(apiData.gc_10.front());
            if (!apiData.gc_40.empty()) c->setRadius(apiData.gc_40.front());
            break;
        }
        case RS2::EntityEllipse: {
            auto* ellipse = static_cast<RS_Ellipse*>(entity);
            if (!apiData.gc_10.empty()) ellipse->setCenter(apiData.gc_10.front());
            if (!apiData.gc_11.empty()) ellipse->setMajorP(apiData.gc_11.front());
            if (!apiData.gc_40.empty()) ellipse->setRatio(apiData.gc_40.front());
            break;
        }
        case RS2::EntityInsert: {
            auto* ins = static_cast<RS_Insert*>(entity);
            if (!apiData.gc_10.empty()) ins->setInsertionPoint(apiData.gc_10.front());

            RS_Vector scale = ins->getScale();
            if (!apiData.gc_41.empty()) scale.x = apiData.gc_41.front();
            if (!apiData.gc_42.empty()) scale.y = apiData.gc_42.front();
            if (!apiData.gc_43.empty()) scale.z = apiData.gc_43.front();
            ins->setScale(scale);

            RS_Vector spacing = ins->getSpacing();
            if (!apiData.gc_44.empty()) spacing.x = apiData.gc_44.front();
            if (!apiData.gc_45.empty()) spacing.y = apiData.gc_45.front();
            ins->setSpacing(spacing);

            if (!apiData.gc_50.empty()) ins->setAngle(apiData.gc_50.front());
            if (!apiData.gc_70.empty()) ins->setCols(static_cast<int>(apiData.gc_70.front()));
            if (!apiData.gc_71.empty()) ins->setRows(static_cast<int>(apiData.gc_71.front()));
            break;
        }
        case RS2::EntityMText: {
            auto* mt = static_cast<RS_MText*>(entity);
            if (!apiData.gc_10.empty()) mt->moveRef(mt->getInsertionPoint(), apiData.gc_10.front());
            if (!apiData.text.isEmpty())  mt->setText(apiData.text);
            if (!apiData.style.isEmpty()) mt->setStyle(apiData.style);
            break;
        }
        case RS2::EntityText: {
            auto* t = static_cast<RS_Text*>(entity);
            if (!apiData.gc_10.empty()) t->moveRef(t->getInsertionPoint(), apiData.gc_10.front());
            if (!apiData.text.isEmpty())  t->setText(apiData.text);
            if (!apiData.style.isEmpty()) t->setStyle(apiData.style);
            break;
        }
        default:
            return false;
    }

    if (!apiData.xdata.empty()) {
        entity->setDrwExtData(apiData.xdata);
    }
    entity->setPen(apiData.pen);
    entity->update();
    if (RS_GraphicView* v = getGraphicView()) {
        v->redraw(RS2::RedrawDrawing);
    }
    return true;
}


bool RS_ScriptingApi::getTile(const char *key, std::string &result)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }

    for (auto& tile : dclTiles) {
        if (tile->value().dialog_Id != dialogId->value()) {
            continue;
        }
        if (noQuotes(tile->value().key) == key) {
            switch (tile->value().id) {
                case EDIT_BOX:
                    result = qUtf8Printable(static_cast<const lclEdit*>(tile)->edit()->text());
                    break;
                case LIST_BOX: {
                    auto* lw = static_cast<const lclListBox*>(tile)->list();
                    if (tile->value().multiple_select) {
                        QStringList indices;
                        for (int i = 0; i < lw->count(); ++i) {
                            if (lw->item(i)->isSelected()) {
                                indices << QString::number(i);
                            }
                        }
                        result = indices.join(" ").toStdString();
                    } else {
                        result = std::to_string(lw->currentRow());
                    }
                    break;
                }
                case BUTTON:
                    result = qUtf8Printable(static_cast<const lclButton*>(tile)->button()->text());
                    break;
                case RADIO_BUTTON:
                    result = static_cast<const lclRadioButton*>(tile)->button()->isChecked() ? "1" : "0";
                    break;
                case TOGGLE:
                    result = static_cast<const lclToggle*>(tile)->toggle()->isChecked() ? "1" : "0";
                    break;
                case TEXT:
                case ERRTILE:
                    result = qUtf8Printable(static_cast<const lclLabel*>(tile)->label()->text());
                    break;
                case POPUP_LIST:
                    result = std::to_string(static_cast<const lclPopupList*>(tile)->list()->currentIndex());
                    break;
                case SLIDER:
                    result = std::to_string(static_cast<const lclSlider*>(tile)->slider()->value());
                    break;
                case SCROLL:
                    result = std::to_string(static_cast<const lclScrollBar*>(tile)->slider()->value());
                    break;
                case DIAL:
                    result = std::to_string(static_cast<const lclDial*>(tile)->slider()->value());
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::getAttr(const char *key, const char *attr, std::string &result)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }

    for (auto& tile : dclTiles) {
        if (tile->value().dialog_Id != dialogId->value()) {
            continue;
        }
        if (noQuotes(tile->value().key) == key) {
            switch (getDclAttributeId(attr)) {
                case ACTION:                result = tile->value().action; break;
                case ALIGNMENT:             result = std::to_string(static_cast<int>(tile->value().alignment)); break;
                case ALLOW_ACCEPT:          result = boolToString(tile->value().allow_accept); break;
                case ASPECT_RATIO:          result = std::to_string(tile->value().aspect_ratio); break;
                case BIG_INCREMENT:         result = std::to_string(tile->value().big_increment); break;
                case CHILDREN_ALIGNMENT: {
                    for (int i = 0; i < MAX_DCL_POS; i++) {
                        if (tile->value().children_alignment == dclPosition[i].pos) {
                            result = dclPosition[i].name;
                            break;
                        }
                    }
                    break;
                }
                case CHILDREN_FIXED_HEIGHT: result = boolToString(tile->value().children_fixed_height); break;
                case CHILDREN_FIXED_WIDTH:  result = boolToString(tile->value().children_fixed_width); break;
                case COLOR: {
                    bool found = false;
                    for (int i = 0; i < MAX_DCL_COLOR; i++) {
                        if (tile->value().color == dclColor[i].color) {
                            result = dclColor[i].name;
                            found = true;
                            break;
                        }
                    }
                    if (!found) {
                        result = std::to_string(static_cast<int>(tile->value().color));
                    }
                    break;
                }
                case EDIT_LIMIT:            result = std::to_string(tile->value().edit_limit); break;
                case EDIT_WIDTH:            result = std::to_string(tile->value().edit_width); break;
                case FIXED_HEIGHT:          result = boolToString(tile->value().fixed_height); break;
                case FIXED_WIDTH:           result = boolToString(tile->value().fixed_width); break;
                case FIXED_WIDTH_FONT:      result = boolToString(tile->value().fixed_width_font); break;
                case HEIGHT:                result = std::to_string(tile->value().height); break;
                case INITIAL_FOCUS:         result = tile->value().initial_focus; break;
                case IS_BOLD:               result = boolToString(tile->value().is_bold); break;
                case IS_CANCEL:             result = boolToString(tile->value().is_cancel); break;
                case IS_DEFAULT:            result = boolToString(tile->value().is_default); break;
                case IS_ENABLED:            result = boolToString(tile->value().is_enabled); break;
                case IS_TAB_STOP:           result = boolToString(tile->value().is_tab_stop); break;
                case KEY:                   result = tile->value().key; break;
                case LABEL:                 result = tile->value().label; break;
                case LAYOUT: {
                    for (int i = 0; i < MAX_DCL_POS; i++) {
                        if (tile->value().layout == dclPosition[i].pos) {
                            result = dclPosition[i].name;
                            break;
                        }
                    }
                    break;
                }
                case LIST:                  result = tile->value().list; break;
                case MAX_VALUE:             result = std::to_string(tile->value().max_value); break;
                case MIN_VALUE:             result = std::to_string(tile->value().min_value); break;
                case MNEMONIC:              result = tile->value().mnemonic; break;
                case MULTIPLE_SELECT:       result = boolToString(tile->value().multiple_select); break;
                case PASSWORD_CHAR:         result = tile->value().password_char; break;
                case SMALL_INCREMENT:       result = std::to_string(tile->value().small_increment); break;
                case TABS:                  result = tile->value().tabs; break;
                case TAB_TRUNCATE:          result = boolToString(tile->value().tab_truncate); break;
                case VALUE:                 result = tile->value().value; break;
                case WIDTH:                 result = std::to_string(tile->value().width); break;
                default:                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::modeTile(const char *key, int mode)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId) {
        return false;
    }

    auto applyWidgetMode = [mode](QWidget* w) -> bool {
        switch (mode) {
            case 0: w->setEnabled(true);  return true;
            case 1: w->setEnabled(false); return true;
            case 2: w->setFocus();        return true;
            default: return false;
        }
    };

    for (auto& tile : dclTiles) {
        if (tile->value().dialog_Id != dialogId->value()) {
            continue;
        }

        if (noQuotes(tile->value().key) == key) {
            switch (tile->value().id) {
                case EDIT_BOX: {
                    auto* e = static_cast<const lclEdit*>(tile)->edit();
                    if (mode == 3) { e->selectAll(); return true; }
                    return applyWidgetMode(e);
                }
                case LIST_BOX: {
                    auto* lb = static_cast<const lclListBox*>(tile)->list();
                    if (mode == 3) { lb->selectAll(); return true; }
                    return applyWidgetMode(lb);
                }
                case BUTTON:       return applyWidgetMode(static_cast<const lclButton*>(tile)->button());
                case RADIO_BUTTON: return applyWidgetMode(static_cast<const lclRadioButton*>(tile)->button());
                case TOGGLE:       return applyWidgetMode(static_cast<const lclToggle*>(tile)->toggle());
                case TEXT:         return applyWidgetMode(static_cast<const lclLabel*>(tile)->label());
                case POPUP_LIST:   return applyWidgetMode(static_cast<const lclPopupList*>(tile)->list());
                case SLIDER:       return applyWidgetMode(static_cast<const lclSlider*>(tile)->slider());
                case SCROLL:       return applyWidgetMode(static_cast<const lclScrollBar*>(tile)->slider());
                case DIAL:         return applyWidgetMode(static_cast<const lclDial*>(tile)->slider());
                default:           return false;
            }
        }
    }
    return false;
}


bool RS_ScriptingApi::startList(const char *key, int operation, int index)
{
    const lclInteger *dialogId  = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key)
        {
            if (operation == -1)
            {
                dclEnv->set("start_list_operation", lcl::integer(2));
            }
            else
            {
                dclEnv->set("start_list_operation", lcl::integer(operation));
            }

            if (index == -1)
            {
                dclEnv->set("start_list_index", lcl::nilValue());
            }
            else
            {
                dclEnv->set("start_list_index", lcl::integer(index));
            }

            dclEnv->set("start_list_key", lcl::string(key));
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::addList(const char *val, std::string &result)
{
    const lclString  *key       = VALUE_CAST(lclString, dclEnv->get("start_list_key"));
    const lclInteger *operation = VALUE_CAST(lclInteger, dclEnv->get("start_list_operation"));
    const lclInteger *dialogId  = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    if (key)
    {
        qDebug() << "addList key: " << key->value().c_str();
        for (auto & tile : dclTiles)
        {
            if(tile->value().dialog_Id != dialogId->value())
            {
                continue;
            }
            if (noQuotes(tile->value().key) == key->value())
            {
                if (tile->value().id == LIST_BOX)
                {
                    qDebug() <<  "addList got LIST_BOX";
                    const lclListBox *lb = static_cast<const lclListBox*>(tile);
                    if(operation->value() == 1)
                    {
                        if(dclEnv->get("start_list_index").ptr()->print(true).compare("nil") == 0)
                        {
                            return false;
                        }
                        const lclInteger *index = VALUE_CAST(lclInteger, dclEnv->get("start_list_index"));
                        QListWidgetItem *item = lb->list()->item(index->value());
                        if (!item) return false; // protect Out-of-Range-Index!
                        item->setText(val);
                        result = std::string(val);
                        return true;
                    }
                    if(operation->value() == 3)
                    {
                        lb->list()->clear();
                    }
                    if(operation->value() == 2 ||
                        operation->value() == 3)
                    {
                        lb->list()->addItem(new QListWidgetItem(val, lb->list()));
                        if(noQuotes(tile->value().value) != "")
                        {
                            bool ok;
                            int i = QString::fromStdString(noQuotes(tile->value().value)).toInt(&ok);

                            if (ok && lb->list()->count() == i)
                            {
                                lb->list()->setCurrentRow(i-1);
                            }
                        }
                        result = std::string(val);
                        return true;
                    }
                }
                if (tile->value().id == POPUP_LIST)
                {
                    qDebug() <<  "addList got POPUP_LIST";
                    const lclPopupList *pl = static_cast<const lclPopupList*>(tile);
                    if(operation->value() == 1)
                    {
                        if(dclEnv->get("start_list_index").ptr()->print(true).compare("nil") == 0)
                        {
                            return false;
                        }
                        const lclInteger *index = VALUE_CAST(lclInteger, dclEnv->get("start_list_index"));
                        pl->list()->setItemText(index->value(), val);
                        result = std::string(val);
                        return true;
                    }
                    if(operation->value() == 3)
                    {
                        pl->list()->clear();
                    }
                    if(operation->value() == 2 ||
                        operation->value() == 3)
                    {
                        pl->list()->addItem(val);
                        if(noQuotes(tile->value().value) != "")
                        {
                            bool ok;
                            int i = QString::fromStdString(noQuotes(tile->value().value)).toInt(&ok);

                            if (ok && pl->list()->count() == i)
                            {
                                pl->list()->setCurrentIndex(i-1);
                            }
                        }
                        result = std::string(val);
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

void RS_ScriptingApi::endList()
{
    dclEnv->set("start_list_operation", lcl::nilValue());
    dclEnv->set("start_list_index", lcl::nilValue());
    dclEnv->set("start_list_key", lcl::nilValue());
}

bool RS_ScriptingApi::dimxTile(const char *key, int &x)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key)
        {
            switch (tile->value().id)
            {
                case IMAGE:
                case IMAGE_BUTTON:
                {
                    x = int(tile->value().width);
                    return true;
                }
                    break;
                default:
                    return false;
            }
        }
    }
    return false;
}

bool RS_ScriptingApi::dimyTile(const char *key, int &y)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key)
        {
            switch (tile->value().id)
            {
                case IMAGE:
                case IMAGE_BUTTON:
                {
                    y = int(tile->value().height);
                    return true;
                }
                    break;
                default:
                    return false;
            }
        }
    }
    return false;
}

bool RS_ScriptingApi::fillImage(int x, int y, int width, int height, int color)
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->addRect(x, y, width, height, color);
                }
                    break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->addRect(x, y, width, height, color);
                }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::vectorImage(int x1, int y1, int x2, int y2, int color)
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->addLine(x1, y1, x2, y2, color);
                }
                break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->addLine(x1, y1, x2, y2, color);
                }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::pixImage(int x, int y, int width, int height, const char *path)
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->addPicture(x, y, width, height, tile->value().aspect_ratio, path);
                }
                    break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->addPicture(x, y, width, height, tile->value().aspect_ratio, path);
                }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::slideImage(int x, int y, int width, int height, const char *path)
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->addSlide(x, y, width, height, tile->value().aspect_ratio, path);
                }
                    break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->addSlide(x, y, width, height, tile->value().aspect_ratio, path);
                }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::textImage(int x, int y, int width, int height, const char *text, int color)
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->addText(x, y, width, height, text, color);
                }
                    break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->addText(x, y, width, height, text, color);
                }
                    break;
                default:
                    return false;
            }
            return true;
        }
    }
    return false;
}

void RS_ScriptingApi::endImage()
{
    const lclString *key = VALUE_CAST(lclString, dclEnv->get("start_image_key"));
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key->value())
        {
            switch (tile->value().id)
            {
                case IMAGE:
                {
                    const lclImage* img = static_cast<const lclImage*>(tile);
                    img->image()->repaint();
                }
                    break;
                case IMAGE_BUTTON:
                {
                    const lclImageButton* img = static_cast<const lclImageButton*>(tile);
                    img->button()->repaint();
                }
                    break;
                default: {}
                    break;
            }
        }
    }
}

bool RS_ScriptingApi::startImage(const char *key)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));

    for (auto & tile : dclTiles)
    {
        if(tile->value().dialog_Id != dialogId->value())
        {
            continue;
        }
        if (noQuotes(tile->value().key) == key)
        {
            dclEnv->set("start_image_key", lcl::string(key));
            return true;
        }
    }

    return false;
}

bool RS_ScriptingApi::setvar(const char *var, double v1, double v2, const char *str_value)
{
    RS_Graphic *graphic = RS_SCRIPTINGAPI->getGraphic();

    if(!graphic)
    {
        return false;
    }

    const QString sysvar = var;
    int int_value = static_cast<int>(v1);

    if (sysvar.toUpper() == "$ANGBASE")
    {
        graphic->addVariable("$ANGBASE", v1, 50);
        return true;
    }

    else if (sysvar.toUpper() == "ANGDIR")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$ANGDIR", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "AUNITS")
    {
        if (int_value > -1 && int_value < 5)
        {
            graphic->addVariable("$AUNITS", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "AUPREC")
    {
        if (int_value > -1 && int_value < 9)
        {
            graphic->addVariable("$AUPREC", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "CLAYER")
    {
        graphic->addVariable("$CLAYER", str_value, 8);
        return true;
    }

    else if (sysvar.toUpper() == "DIMSTYLE")
    {
        graphic->addVariable("$DIMSTYLE", str_value, 2);
        return true;
    }

    else if (sysvar.toUpper() == "DIMSCALE")
    {
        graphic->addVariable("$DIMSCALE", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMASZ")
    {
        graphic->addVariable("$DIMASZ", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMEXO")
    {
        graphic->addVariable("$DIMEXO", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMEXE")
    {
        graphic->addVariable("$DIMEXE", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMFXL")
    {
        graphic->addVariable("$DIMFXL", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMTXT")
    {
        graphic->addVariable("$DIMTXT", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMTSZ")
    {
        graphic->addVariable("$DIMTSZ", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMLFAC")
    {
        graphic->addVariable("$DIMLFAC", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMGAP")
    {
        graphic->addVariable("$DIMGAP", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "DIMTIH")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$DIMTIH", int_value, 70);
            return true;
        }
    }

    else if (sysvar.toUpper() == "DIMZIN")
    {
        if (int_value > -1 && int_value < 13)
        {
            graphic->addVariable("$DIMZIN", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMAZIN")
    {
        if (int_value > -1 && int_value < 4)
        {
            graphic->addVariable("$DIMAZIN", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMCLRD")
    {
        if (int_value > -1 && int_value < 257)
        {
            graphic->addVariable("$DIMCLRD", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMCLRE")
    {
        if (int_value > -1 && int_value < 257)
        {
            graphic->addVariable("$DIMCLRE", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMCLRT")
    {
        graphic->addVariable("$DIMCLRT", int_value, 70);
        return true;
    }

    else if (sysvar.toUpper() == "DIMADEC")
    {
        if (int_value > -2 && int_value < 9)
        {
            graphic->addVariable("$DIMADEC", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMDEC")
    {
        if (int_value > -2 && int_value < 5)
        {
            graphic->addVariable("$DIMDEC", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMAUNIT")
    {
        if (int_value > -2 && int_value < 4)
        {
            graphic->addVariable("$DIMAUNIT", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMLUNIT")
    {
        if (int_value > -1 && int_value < 7)
        {
            graphic->addVariable("$DIMLUNIT", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMDSEP")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$DIMLUNIT", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMFXLON")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$DIMFXLON", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMTXSTY")
    {
        graphic->addVariable("$DIMTXSTY", str_value, 2);
        return true;
    }

    else if (sysvar.toUpper() == "DIMLWD")
    {
        switch (int_value)
        {
        case -1:
        case -2:
        case -3:
        case 0:
        case 5:
        case 9:
        case 13:
        case 15:
        case 18:
        case 20:
        case 25:
        case 30:
        case 35:
        case 40:
        case 50:
        case 53:
        case 60:
        case 70:
        case 80:
        case 90:
        case 100:
        case 106:
        case 120:
        case 140:
        case 158:
        case 200:
        case 211:
        {
            graphic->addVariable("$DIMLWD", int_value, 70);
            break;
        }

        default:
        {
            return false;
        }
        }
        return true;
    }

    else if (sysvar.toUpper() == "DIMLWE")
    {
        switch (int_value)
        {
        case -1:
        case -2:
        case -3:
        case 0:
        case 5:
        case 9:
        case 13:
        case 15:
        case 18:
        case 20:
        case 25:
        case 30:
        case 35:
        case 40:
        case 50:
        case 53:
        case 60:
        case 70:
        case 80:
        case 90:
        case 100:
        case 106:
        case 120:
        case 140:
        case 158:
        case 200:
        case 211:
        {
            graphic->addVariable("$DIMLWE", int_value, 70);
            break;
        }

        default:
        {
            return false;
        }
        }
        return true;
    }

    else if (sysvar.toUpper() == "DWGCODEPAGE")
    {
        graphic->addVariable("$DWGCODEPAGE", str_value, 7);
        return true;
    }

    else if (sysvar.toUpper() == "GRIDMODE")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$GRIDMODE", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "GRIDUNIT")
    {

        graphic->addVariable("GRIDUNIT", RS_Vector(v1, v2), 10);
        return true;
    }

    else if (sysvar.toUpper() == "INPUTHISTORYMODE")
    {
        switch (int_value)
        {
        case 0:
        case 1:
        case 2:
        case 4:
        case 8:
        {
            LC_SET("INPUTHISTORYMODE", int_value);
            break;
        }
        default:
        {
            return false;
        }
        }

        return true;
    }

    else if (sysvar.toUpper() == "INSUNITS")
    {
        if (int_value > -1 && int_value < 22)
        {
            graphic->addVariable("$INSUNITS", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "LUNITS")
    {
        if (int_value > -1 && int_value < 6)
        {
            graphic->addVariable("$LUNITS", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "LUPREC")
    {
        if (int_value > -1 && int_value < 8)
        {
            graphic->addVariable("$LUPREC", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "PDMODE")
    {
        switch (int_value)
        {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 32:
        case 33:
        case 34:
        case 35:
        case 36:
        case 64:
        case 65:
        case 66:
        case 67:
        case 68:
        case 96:
        case 97:
        case 98:
        case 99:
        case 100:
        {
            graphic->addVariable("$PDMODE", int_value, DXF_FORMAT_GC_PDMode);
            break;
        }
        default:
        {
            return false;
        }
        }

        return true;
    }

    else if (sysvar.toUpper() == "PDSIZE")
    {
        graphic->addVariable("$PDSIZE", v1, DXF_FORMAT_GC_PDSize);
        return true;
    }

    else if (sysvar.toUpper() == "PSVPSCALE")
    {
        graphic->addVariable("PSVPSCALE", v1, 40);
        return true;
    }

    else if (sysvar.toUpper() == "SNAPSTYL")
    {
        if (int_value == 1 || int_value == 0)
        {
            graphic->addVariable("$SNAPSTYLE", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "SNAPISOPAIR")
    {
        if (int_value > -1 && int_value < 3)
        {
            graphic->addVariable("$SNAPISOPAIR", int_value, 70);
        }
        return true;
    }

    else if (sysvar.toUpper() == "TEXTSTYLE")
    {
        graphic->addVariable("$TEXTSTYLE", str_value, 7);
        return true;
    }
    else if (sysvar.toUpper() == "LTSCALE")
    {
        if (v1 > 0.0) graphic->addVariable("$LTSCALE", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "CELTSCALE")
    {
        if (v1 > 0.0) graphic->addVariable("$CELTSCALE", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "TEXTSIZE")
    {
        if (v1 > 0.0) graphic->addVariable("$TEXTSIZE", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "LIMMIN")
    {
        graphic->addVariable("$LIMMIN", RS_Vector(v1, v2), 10);
        return true;
    }
    else if (sysvar.toUpper() == "LIMMAX")
    {
        graphic->addVariable("$LIMMAX", RS_Vector(v1, v2), 10);
        return true;
    }
    else if (sysvar.toUpper() == "INSBASE")
    {
        graphic->addVariable("$INSBASE", RS_Vector(v1, v2, 0.0), 10);
        return true;
    }
    else if (sysvar.toUpper() == "FILLMODE")
    {
        graphic->addVariable("$FILLMODE", int_value ? 1 : 0, 70);
        return true;
    }
    else if (sysvar.toUpper() == "SPLINESEGS")
    {
        graphic->addVariable("$SPLINESEGS", int_value, 70);
        return true;
    }
    else if (sysvar.toUpper() == "PLINEWID")
    {
        graphic->addVariable("$PLINEWID", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "FILLETRAD")
    {
        graphic->addVariable("$FILLETRAD", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "CHAMFERA")
    {
        graphic->addVariable("$CHAMFERA", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "CHAMFERB")
    {
        graphic->addVariable("$CHAMFERB", v1, 40);
        return true;
    }
    else if (sysvar.toUpper() == "PAPERSIZE")
    {
        LC_PlotSettings ps(graphic);
        ps.setPaperSizeName(QString::fromUtf8(str_value));
        return true;
    }
    else if (sysvar.toUpper() == "PAPERWIDTH")
    {
        LC_PlotSettings ps(graphic);
        ps.setPaperWidthMm(v1);
        return true;
    }
    else if (sysvar.toUpper() == "PAPERHEIGHT")
    {
        LC_PlotSettings ps(graphic);
        ps.setPaperHeightMm(v1);
        return true;
    }
    else if (sysvar.toUpper() == "PLOTROTATION")
    {
        LC_PlotSettings ps(graphic);
        ps.setPlotRotation(int_value);
        return true;
    }

    else
    {}

    return false;
}

RS_ScriptingApi::SysVarResult RS_ScriptingApi::getvar(const char *var, int &int_result, double &v1_result, double &v2_result, double &v3_result, std::string &str_result)
{
    RS_Graphic *graphic = getGraphic();
    if (!graphic) {
        return RS_ScriptingApi::None;
    }

    const QString sysvar = QString(var).toUpper();

    if (sysvar == "ACADVER") {
        QString acadver = graphic->getVariableString("$ACADVER", "");
        static const QRegularExpression regexp(QStringLiteral("[a-zA-Z]"));
        acadver.replace(regexp, "");
        str_result = acadver.toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "ANGBASE") {
        v1_result = graphic->getVariableDouble("$ANGBASE", 0.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "ANGDIR") {
        int_result = graphic->getVariableInt("$ANGDIR", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "AUNITS") {
        int_result = graphic->getVariableInt("$AUNITS", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "AUPREC") {
        int_result = graphic->getVariableInt("$AUPREC", 4);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "CLAYER") {
        str_result = graphic->getVariableString("$CLAYER", "0").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "DIMSTYLE") {
        str_result = graphic->getVariableString("$DIMSTYLE", "Standard").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "DIMSCALE") {
        v1_result = graphic->getVariableDouble("$DIMSCALE", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMASZ") {
        v1_result = graphic->getVariableDouble("$DIMASZ", 2.5);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMEXO") {
        v1_result = graphic->getVariableDouble("$DIMEXO", 0.625);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMEXE") {
        v1_result = graphic->getVariableDouble("$DIMEXE", 1.25);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMFXL") {
        v1_result = graphic->getVariableDouble("$DIMFXL", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMTXT") {
        v1_result = graphic->getVariableDouble("$DIMTXT", 2.5);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMTSZ") {
        v1_result = graphic->getVariableDouble("$DIMTSZ", 2.5);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMLFAC") {
        v1_result = graphic->getVariableDouble("$DIMLFAC", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMGAP") {
        v1_result = graphic->getVariableDouble("$DIMGAP", 0.625);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "DIMTIH") {
        int_result = graphic->getVariableInt("$DIMTIH", 2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMZIN") {
        int_result = graphic->getVariableInt("$DIMZIN", 1);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMAZIN") {
        int_result = graphic->getVariableInt("$DIMAZIN", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMCLRD") {
        int_result = graphic->getVariableInt("$DIMCLRD", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMCLRE") {
        int_result = graphic->getVariableInt("$DIMCLRE", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMCLRT") {
        int_result = graphic->getVariableInt("$DIMCLRT", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMADEC") {
        int_result = graphic->getVariableInt("$DIMADEC", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMDEC") {
        int_result = graphic->getVariableInt("$DIMDEC", 2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMAUNIT") {
        int_result = graphic->getVariableInt("$DIMAUNIT", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMLUNIT") {
        int_result = graphic->getVariableInt("$DIMLUNIT", 2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMDSEP") {
        int_result = graphic->getVariableInt("$DIMDSEP", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMFXLON") {
        int_result = graphic->getVariableInt("$DIMFXLON", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMTXSTY") {
        str_result = graphic->getVariableString("$DIMTXSTY", "standard").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "DIMLWD") {
        int_result = graphic->getVariableInt("$DIMLWD", -2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DIMLWE") {
        int_result = graphic->getVariableInt("$DIMLWE", -2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DWGCODEPAGE") {
        str_result = graphic->getVariableString("$DWGCODEPAGE", "ANSI_1252").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "EXTMIN") {
        const RS_Vector extMin = graphic->getMin();
        v1_result = extMin.x;
        v2_result = extMin.y;
        v3_result = extMin.z;
        return RS_ScriptingApi::Vector3D;
    }
    else if (sysvar == "EXTMAX") {
        const RS_Vector extMax = graphic->getMax();
        v1_result = extMax.x;
        v2_result = extMax.y;
        v3_result = extMax.z;
        return RS_ScriptingApi::Vector3D;
    }
    else if (sysvar == "GRIDMODE") {
        int_result = graphic->getVariableInt("$GRIDMODE", 1);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "GRIDUNIT") {
        const RS_Vector spacing = graphic->getVariableVector("$GRIDUNIT", RS_Vector(0.0, 0.0));
        v1_result = spacing.x;
        v2_result = spacing.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "INPUTHISTORYMODE") {
        int_result = LC_GET_INT("INPUTHISTORYMODE", 1);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "INSUNITS") {
        int_result = graphic->getVariableInt("$INSUNITS", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "LUNITS") {
        int_result = graphic->getVariableInt("$LUNITS", 2);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "LUPREC") {
        int_result = graphic->getVariableInt("$LUPREC", 4);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "PDMODE") {
        int_result = graphic->getVariableInt("$PDMODE", LC_DEFAULTS_PDMode);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "PDSIZE") {
        v1_result = graphic->getVariableDouble("$PDSIZE", LC_DEFAULTS_PDSize);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "PSVPSCALE") {
        v1_result = graphic->getVariableDouble("$PSVPSCALE", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "UCSNAME") {
        str_result = graphic->getVariableString("$UCSNAME", "").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "UCSORG") {
        const RS_Vector origin = graphic->getVariableVector("$UCSORG", RS_Vector(0.0, 0.0));
        v1_result = origin.x;
        v2_result = origin.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "UCSORTHOVIEW") {
        int_result = graphic->getVariableInt("$UCSORTHOVIEW", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "UCSXDIR") {
        const RS_Vector xAxis = graphic->getVariableVector("$UCSXDIR", RS_Vector(0.0, 0.0));
        v1_result = xAxis.x;
        v2_result = xAxis.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "UCSYDIR") {
        const RS_Vector yAxis = graphic->getVariableVector("$UCSYDIR", RS_Vector(0.0, 0.0));
        v1_result = yAxis.x;
        v2_result = yAxis.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "SNAPSTYL") {
        int_result = graphic->getVariableInt("$SNAPSTYLE", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "SNAPISOPAIR") {
        int_result = graphic->getVariableInt("$SNAPISOPAIR", 0);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "TEXTSTYLE") {
        str_result = graphic->getVariableString("$TEXTSTYLE", "Standard").toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "LTSCALE") {
        v1_result = graphic->getVariableDouble("$LTSCALE", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "CELTSCALE") {
        v1_result = graphic->getVariableDouble("$CELTSCALE", 1.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "TEXTSIZE") {
        v1_result = graphic->getVariableDouble("$TEXTSIZE", 2.5);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "LIMMIN") {
        const RS_Vector lim = graphic->getVariableVector("$LIMMIN", RS_Vector(0.0, 0.0));
        v1_result = lim.x;
        v2_result = lim.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "LIMMAX") {
        const RS_Vector lim = graphic->getVariableVector("$LIMMAX", RS_Vector(420.0, 297.0));
        v1_result = lim.x;
        v2_result = lim.y;
        return RS_ScriptingApi::Vector2D;
    }
    else if (sysvar == "INSBASE") {
        const RS_Vector base = graphic->getVariableVector("$INSBASE", RS_Vector(0.0, 0.0, 0.0));
        v1_result = base.x;
        v2_result = base.y;
        v3_result = base.z;
        return RS_ScriptingApi::Vector3D;
    }
    else if (sysvar == "FILLMODE") {
        int_result = graphic->getVariableInt("$FILLMODE", 1);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "SPLINESEGS") {
        int_result = graphic->getVariableInt("$SPLINESEGS", 8);
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "PLINEWID") {
        v1_result = graphic->getVariableDouble("$PLINEWID", 0.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "FILLETRAD") {
        v1_result = graphic->getVariableDouble("$FILLETRAD", 0.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "CHAMFERA") {
        v1_result = graphic->getVariableDouble("$CHAMFERA", 0.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "CHAMFERB") {
        v1_result = graphic->getVariableDouble("$CHAMFERB", 0.0);
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "PAPERSIZE") {
        LC_PlotSettings ps(graphic);
        str_result = ps.getPaperSizeName().toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "PAPERWIDTH") {
        LC_PlotSettings ps(graphic);
        v1_result = ps.getPaperWidthMm();
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "PAPERHEIGHT") {
        LC_PlotSettings ps(graphic);
        v1_result = ps.getPaperHeightMm();
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "PLOTSCALE") {
        LC_PlotSettings ps(graphic);
        v1_result = ps.getStandardScaleFactor();
        return RS_ScriptingApi::Double;
    }
    else if (sysvar == "PLOTROTATION") {
        LC_PlotSettings ps(graphic);
        int_result = ps.getPlotRotation();
        return RS_ScriptingApi::Int;
    }
    else if (sysvar == "DWGNAME") {
        QFileInfo fi(graphic->getFilename());
        str_result = fi.fileName().isEmpty() ? "unnamed.dxf" : fi.fileName().toStdString();
        return RS_ScriptingApi::String;
    }
    else if (sysvar == "DWGPREFIX") {
        QFileInfo fi(graphic->getFilename());
        str_result = fi.absolutePath().toStdString();
        return RS_ScriptingApi::String;
    }

    return RS_ScriptingApi::None;
}

RS_EntityContainer* RS_ScriptingApi::getContainer() const
{
    auto& appWin = QC_ApplicationWindow::getAppWindow();
    if (!appWin) {
        return nullptr;
    }
    RS_GraphicView* graphicView = appWin->getCurrentGraphicView();
    return graphicView == nullptr ? nullptr : graphicView->getDocument();
}

RS_Document* RS_ScriptingApi::getDocument() const
{
    auto& appWin = QC_ApplicationWindow::getAppWindow();
    return appWin ? appWin->getCurrentDocument() : nullptr;
}

RS_Graphic* RS_ScriptingApi::getGraphic() const
{
    auto& appWin = QC_ApplicationWindow::getAppWindow();
    if (!appWin) {
        return nullptr;
    }
    RS_Document* d = appWin->getCurrentDocument();
    if (d && d->rtti() == RS2::EntityGraphic) {
        return static_cast<RS_Graphic*>(d);
    }
    return nullptr;
}

RS_GraphicView* RS_ScriptingApi::getGraphicView() const
{
    auto& appWin = QC_ApplicationWindow::getAppWindow();
    return appWin ? appWin->getCurrentGraphicView() : nullptr;
}

LC_GraphicViewport* RS_ScriptingApi::getViewPort() const
{
    RS_GraphicView *gv = getGraphicView();
    return gv == nullptr ? nullptr : gv->getViewPort();
}

bool RS_ScriptingApi::ssmemb(unsigned int id, unsigned int ss) const
{
    lclValuePtr value = shadowEnv->get(getSelectionName(ss));
    if (!value) {
        return false;
    }
    const lclList* list = DYNAMIC_CAST(lclList, value);
    if (!list || list->isEmpty()) {
        return false;
    }

    for (auto it = list->begin(), end = list->end(); it != end; ++it) {
        if (const lclInteger* idVal = DYNAMIC_CAST(lclInteger, *it)) {
            if (idVal->value() == id) {
                return true;
            }
        }
    }
    return false;
}

bool RS_ScriptingApi::sssetfirst(unsigned int ss)
{
    RS_Document* doc = getDocument();
    RS_GraphicView* gv = getGraphicView();
    RS_EntityContainer* container = getContainer();
    if (!doc || !gv || !container) {
        return false;
    }

    // Zuerst aktuelle Auswahl aufheben (entspricht (sssetfirst nil nil))
    RS_Selection sel(gv);
    sel.selectAll(false);

    if (ss == 0) {
        gv->redraw(RS2::RedrawDrawing);
        return true;
    }

    lclValuePtr value = shadowEnv->get(getSelectionName(ss));
    if (!value) {
        return false;
    }
    const lclList* list = DYNAMIC_CAST(lclList, value);
    if (!list) {
        return false;
    }

    for (auto it = list->begin(), end = list->end(); it != end; ++it) {
        if (const lclInteger* idVal = DYNAMIC_CAST(lclInteger, *it)) {
            unsigned int targetId = idVal->value();
            for (auto e : *container) {
                if (e->getId() == targetId && e->isAlive()) {
                    sel.selectSingle(e);
                    break;
                }
            }
        }
    }

    gv->redraw(RS2::RedrawDrawing);
    return true;
}

bool RS_ScriptingApi::ssgetByData(const RS_ScriptingApiData &apiData, unsigned int &id)
{
    std::vector<unsigned int> selection_set;
    if (!getSelectionByData(apiData, selection_set) || selection_set.empty()) {
        return false;
    }

    lclValueVec* items = new lclValueVec(selection_set.size());
    for (size_t i = 0; i < selection_set.size(); ++i) {
        (*items)[i] = lcl::integer(selection_set[i]);
    }

    id = getNewSelectionId();
    shadowEnv->set(getSelectionName(id), lcl::list(items));
    return true;
}

bool RS_ScriptingApi::ssgetAll(unsigned int &id)
{
    std::vector<unsigned int> selection_set;
    if (!selectAll(selection_set) || selection_set.empty()) {
        return false;
    }

    lclValueVec* items = new lclValueVec(selection_set.size());
    for (size_t i = 0; i < selection_set.size(); ++i) {
        (*items)[i] = lcl::integer(selection_set[i]);
    }

    id = getNewSelectionId();
    shadowEnv->set(getSelectionName(id), lcl::list(items));
    return true;
}

bool RS_ScriptingApi::clientDataTile(const char *key, const char *data)
{
    const lclInteger *dialogId = VALUE_CAST(lclInteger, dclEnv->get("load_dialog_id"));
    if (!dialogId || !key || !data) {
        return false;
    }
    dclEnv->set(std::to_string(dialogId->value()) + "_" + key + "_data", lcl::string(data));
    return true;
}


bool RS_ScriptingApi::entget(unsigned int id, RS_ScriptingApiData &out, const std::vector<QString>& appFilter) const
{
    RS_Graphic *graphic = getGraphic();
    if (!graphic || id == 0) {
        return false;
    }

    RS_Entity *e = nullptr;
    for (RS_Entity *cand = graphic->firstEntity(RS2::ResolveNone);
         cand; cand = graphic->nextEntity(RS2::ResolveNone))
    {
        if (cand->isAlive() && cand->getId() == id) {
            e = cand;
            break;
        }
    }

    if (!e) {
        return false;
    }

    out = RS_ScriptingApiData();
    out.id.push_back(e->getId());
    out.parentId = e->getParent() ? e->getParent()->getId() : 0;
    out.handle = QString::fromStdString(getEntityHndl(e->getId()));

    RS_Pen pen = e->getPen(false);
    out.pen = pen;

    if (pen.getLineType() != RS2::LineByLayer) {
        out.linetype = LC_LineTypeNames::lineTypeToName(pen.getLineType());
    }

    if (pen.getWidth() != RS2::WidthByLayer) {
        int width = static_cast<int>(pen.getWidth());
        out.dxfWidth = (width < 0) ? 1.0 : double(width) / 100.0;
        out.gc_lineWidth.push_back(width);
    }

    RS_Color color = pen.getColor();
    if (!color.isByLayer()) {
        int exact_rgb = -1;
        out.gc_62.push_back(LC_ColorNumbers::colorToNumber(color, &exact_rgb));
        if (exact_rgb >= 0) {
            out.exactRgb = exact_rgb;
            out.gc_420.push_back(exact_rgb);
        }
    }

    out.layer = e->getLayer() ? e->getLayer()->getName() : QStringLiteral("0");
    out.gc_100.push_back(QStringLiteral("AcDbEntity"));

    switch (e->rtti())
    {
        case RS2::EntityPoint: {
            auto* p = static_cast<RS_Point*>(e);
            out.etype = QStringLiteral("POINT");
            out.gc_100.push_back(QStringLiteral("AcDbPoint"));
            out.gc_10.push_back(p->getPos());
            break;
        }
        case RS2::EntityLine: {
            auto* l = static_cast<RS_Line*>(e);
            out.etype = QStringLiteral("LINE");
            out.gc_100.push_back(QStringLiteral("AcDbLine"));
            out.gc_10.push_back(l->getStartpoint());
            out.gc_11.push_back(l->getEndpoint());
            break;
        }
        case RS2::EntityCircle: {
            auto* c = static_cast<RS_Circle*>(e);
            out.etype = QStringLiteral("CIRCLE");
            out.gc_100.push_back(QStringLiteral("AcDbCircle"));
            out.gc_10.push_back(c->getCenter());
            out.gc_40.push_back(c->getRadius());
            break;
        }
        case RS2::EntityArc: {
            auto* a = static_cast<RS_Arc*>(e);
            out.etype = QStringLiteral("ARC");
            out.gc_100.push_back(QStringLiteral("AcDbArc"));
            out.gc_10.push_back(a->getCenter());
            out.gc_40.push_back(a->getRadius());
            out.gc_50.push_back(a->isReversed() ? a->getAngle2() : a->getAngle1());
            out.gc_51.push_back(a->isReversed() ? a->getAngle1() : a->getAngle2());
            break;
        }
        case RS2::EntityEllipse: {
            auto* el = static_cast<RS_Ellipse*>(e);
            out.etype = QStringLiteral("ELLIPSE");
            out.gc_100.push_back(QStringLiteral("AcDbEllipse"));
            out.gc_10.push_back(el->getCenter());
            out.gc_11.push_back(el->getMajorP());
            out.gc_40.push_back(el->getRatio());
            out.gc_41.push_back(el->isReversed() ? el->getData().angle2 : el->getData().angle1);
            out.gc_42.push_back(el->isReversed() ? el->getData().angle1 : el->getData().angle2);
            break;
        }
        case RS2::EntitySolid: {
            auto* sol = static_cast<RS_Solid*>(e);
            out.etype = QStringLiteral("SOLID");
            out.gc_100.push_back(QStringLiteral("AcDbTrace"));
            out.gc_10.push_back(sol->getCorner(0));
            out.gc_11.push_back(sol->getCorner(1));
            out.gc_12.push_back(sol->getCorner(2));
            if (!sol->isTriangle()) {
                out.gc_13.push_back(sol->getCorner(3));
            }
            break;
        }
        case RS2::EntityPolyline: {
            auto* pl = static_cast<RS_Polyline*>(e);
            bool is3d = false;
            for (const auto& v : pl->getRefPoints()) {
                if (v.z != 0.0) { is3d = true; break; }
            }

            if (is3d) {
                out.etype = QStringLiteral("POLYLINE");
                out.gc_100.push_back(QStringLiteral("AcDb3dPolyline"));
                out.gc_70.push_back(8 | (pl->isClosed() ? 1 : 0));
            } else {
                out.etype = QStringLiteral("LWPOLYLINE");
                out.gc_100.push_back(QStringLiteral("AcDbPolyline"));
                out.gc_70.push_back(pl->isClosed() ? 1 : 0);

                RS_Entity* lastSeg = nullptr;
                for (RS_Entity* seg = pl->firstEntity(RS2::ResolveNone);
                     seg; seg = pl->nextEntity(RS2::ResolveNone))
                {
                    lastSeg = seg;
                    double bulge = 0.0;
                    if (seg->rtti() == RS2::EntityArc) {
                        auto* arc = static_cast<RS_Arc*>(seg);
                        double sweep = arc->getAngleLength();
                        bulge = std::tan(sweep / 4.0) * (arc->isReversed() ? -1.0 : 1.0);
                    }
                    out.gc_10.push_back(seg->getStartpoint());
                    out.gc_40.push_back(0.0);
                    out.gc_41.push_back(0.0);
                    out.gc_42.push_back(bulge);
                }
                if (lastSeg && !pl->isClosed()) {
                    out.gc_10.push_back(lastSeg->getEndpoint());
                    out.gc_40.push_back(0.0);
                    out.gc_41.push_back(0.0);
                    out.gc_42.push_back(0.0);
                }
            }
            break;
        }
        case RS2::EntityConstructionLine: {
            auto* xl = static_cast<RS_ConstructionLine*>(e);
            out.etype = QStringLiteral("XLINE");
            out.gc_100.push_back(QStringLiteral("AcDbXline"));
            RS_Vector p1 = xl->getPoint1();
            RS_Vector dir = xl->getPoint2() - p1;
            if (dir.magnitude() > 1e-12) {
                dir.normalize();
            }
            out.gc_10.push_back(p1);
            out.gc_11.push_back(dir);
            break;
        }
        case RS2::EntityDimLeader: {
            auto* ld = static_cast<RS_Leader*>(e);
            const auto& data = ld->getData();
            out.etype = QStringLiteral("LEADER");
            out.style = data.styleName;
            out.gc_100.push_back(QStringLiteral("AcDbLeader"));
            out.gc_71.push_back(data.arrowHead ? 1 : 0);
            out.gc_72.push_back(data.isStraignt ? 0 : 1);
            out.gc_73.push_back(data.flag);
            out.gc_74.push_back(data.hookline);
            out.gc_40.push_back(data.textheight);
            out.gc_41.push_back(data.textwidthX);
            if (!data.vertexes.isEmpty()) {
                for (const auto& v : data.vertexes) {
                    out.gc_10.push_back(v);
                }
            } else {
                RS_Entity* lastSeg = nullptr;
                for (RS_Entity* seg = ld->firstEntity(RS2::ResolveNone);
                     seg; seg = ld->nextEntity(RS2::ResolveNone))
                {
                    lastSeg = seg;
                    out.gc_10.push_back(seg->getStartpoint());
                }
                if (lastSeg) {
                    out.gc_10.push_back(lastSeg->getEndpoint());
                }
            }
            break;
        }
        case RS2::EntitySplinePoints: {
            auto* sp = static_cast<LC_SplinePoints*>(e);
            const auto& data = sp->getData();
            out.etype = QStringLiteral("SPLINE");
            out.gc_100.push_back(QStringLiteral("AcDbSpline"));
            out.gc_70.push_back(data.closed ? 1 : 8);
            out.gc_71.push_back(2);
            out.gc_72.push_back(0);
            out.gc_73.push_back(static_cast<int>(data.controlPoints.size()));
            out.gc_74.push_back(static_cast<int>(data.splinePoints.size()));
            out.gc_42.push_back(data.fitTolerance);
            out.gc_43.push_back(1e-07);
            out.gc_44.push_back(data.fitTolerance);
            for (const auto& cp : data.controlPoints) {
                out.gc_10.push_back(cp);
            }
            for (const auto& fp : data.splinePoints) {
                out.gc_11.push_back(fp);
            }
            break;
        }
        case RS2::EntityDimArc: {
            auto* da = static_cast<LC_DimArc*>(e);
            const auto& ad = da->getData();
            out.etype = QStringLiteral("ARC_DIMENSION");
            out.text = da->getText();
            out.style = da->getStyle();
            out.gc_100.push_back(QStringLiteral("AcDbDimension"));
            out.gc_10.push_back(da->getDefinitionPoint());
            out.gc_11.push_back(da->getMiddleOfText());
            out.gc_70.push_back(ad.arcSymbol);
            out.gc_71.push_back(ad.isPartial ? 1 : 0);
            out.gc_13.push_back(ad.startAngle);
            out.gc_14.push_back(ad.endAngle);
            out.gc_15.push_back(ad.centre);
            out.gc_16.push_back(ad.leaderPt1);
            out.gc_100.push_back(QStringLiteral("AcDbArcDimension"));
            break;
        }
        case RS2::EntityDimOrdinate: {
            auto* dord = static_cast<LC_DimOrdinate*>(e);
            out.etype = QStringLiteral("DIMENSION");
            out.text = dord->getText();
            out.style = dord->getStyle();
            out.gc_100.push_back(QStringLiteral("AcDbDimension"));
            out.gc_10.push_back(dord->getDefinitionPoint());
            out.gc_11.push_back(dord->getMiddleOfText());
            out.gc_70.push_back(6 + 32 + (dord->isForXDirection() ? 64 : 0));
            out.gc_71.push_back(5);
            out.gc_13.push_back(dord->getFeaturePoint());
            out.gc_14.push_back(dord->getLeaderEndPoint());
            out.gc_100.push_back(QStringLiteral("AcDbOrdinateDimension"));
            break;
        }
        case RS2::EntitySpline: {
            auto* spl = static_cast<RS_Spline*>(e);
            out.etype = QStringLiteral("SPLINE");
            out.gc_100.push_back(QStringLiteral("AcDbSpline"));
            out.gc_70.push_back(spl->isClosed() ? 1 : 8);
            out.gc_71.push_back(spl->getDegree());
            out.gc_72.push_back(spl->getNumberOfKnots());
            out.gc_73.push_back(static_cast<int>(spl->getNumberOfControlPoints()));
            out.gc_74.push_back(0);
            out.gc_42.push_back(1e-07);
            out.gc_43.push_back(1e-07);
            out.gc_44.push_back(1e-07);
            for (const auto& cp : spl->getControlPoints()) {
                out.gc_10.push_back(cp);
            }
            for (double k : spl->getData().knotslist) {
                out.gc_40.push_back(k);
            }
            break;
        }
        case RS2::EntityInsert: {
            auto* ins = static_cast<RS_Insert*>(e);
            out.etype = QStringLiteral("INSERT");
            out.block = ins->getName();
            out.gc_100.push_back(QStringLiteral("AcDbBlockReference"));
            out.gc_10.push_back(ins->getInsertionPoint());
            out.gc_41.push_back(ins->getScale().x);
            out.gc_42.push_back(ins->getScale().y);
            out.gc_43.push_back(ins->getScale().z);
            out.gc_50.push_back(ins->getAngle() * 180.0 / M_PI);
            out.gc_70.push_back(ins->getCols());
            out.gc_71.push_back(ins->getRows());
            out.gc_44.push_back(ins->getSpacing().y);
            out.gc_45.push_back(ins->getSpacing().x);
            break;
        }
        case RS2::EntityMText: {
            auto* t = static_cast<RS_MText*>(e);
            out.etype = QStringLiteral("MTEXT");
            out.text = t->getText();
            out.style = t->getStyle();
            out.gc_100.push_back(QStringLiteral("AcDbMText"));
            out.gc_10.push_back(t->getInsertionPoint());
            out.gc_40.push_back(t->getUsedTextHeight());
            out.gc_41.push_back(t->getWidth());
            out.gc_71.push_back(t->getAlignment());

            int dxfDir = 5;
            switch (t->getDrawingDirection()) {
                case RS_MTextData::LeftToRight: dxfDir = 1; break;
                case RS_MTextData::RightToLeft: dxfDir = 2; break;
                case RS_MTextData::TopToBottom: dxfDir = 3; break;
                default: break;
            }
            out.gc_72.push_back(dxfDir);
            out.gc_43.push_back(t->getHeight());
            out.gc_50.push_back(t->getAngle() * 180.0 / M_PI);
            out.gc_73.push_back(t->getLineSpacingStyle() == RS_MTextData::AtLeast ? 1 : 2);
            out.gc_44.push_back(t->getLineSpacingFactor());
            break;
        }
        case RS2::EntityText: {
            auto* t = static_cast<RS_Text*>(e);
            out.etype = QStringLiteral("TEXT");
            out.text = t->getText();
            out.style = t->getStyle();
            out.gc_100.push_back(QStringLiteral("AcDbText"));
            out.gc_10.push_back(t->getInsertionPoint());
            out.gc_40.push_back(t->getHeight());
            out.gc_50.push_back(t->getAngle() * 180.0 / M_PI);
            out.gc_41.push_back(t->getWidthRel());
            out.gc_71.push_back(static_cast<int>(t->getTextGeneration()));
            out.gc_72.push_back(static_cast<int>(t->getHAlign()));

            bool hasAlign = (t->getVAlign() != RS_TextData::VABaseline || t->getHAlign() != RS_TextData::HALeft);
            out.gc_11.push_back(hasAlign ? t->getInsertionPoint() : RS_Vector(0.0, 0.0, 0.0));
            out.gc_73.push_back(static_cast<int>(t->getVAlign()));
            break;
        }
        case RS2::EntityDimLinear:
        case RS2::EntityDimAligned:
        case RS2::EntityDimAngular:
        case RS2::EntityDimRadial:
        case RS2::EntityDimDiametric: {
            auto* dim = static_cast<RS_Dimension*>(e);
            out.etype = QStringLiteral("DIMENSION");
            out.text = dim->getText();
            out.style = dim->getStyle();
            out.gc_100.push_back(QStringLiteral("AcDbDimension"));
            out.gc_10.push_back(dim->getDefinitionPoint());
            out.gc_11.push_back(dim->getMiddleOfText());

            int att = 1;
            if (dim->getHAlign() == RS_MTextData::HACenter) att = 2;
            else if (dim->getHAlign() == RS_MTextData::HARight) att = 3;
            if (dim->getVAlign() == RS_MTextData::VAMiddle) att += 3;
            else if (dim->getVAlign() == RS_MTextData::VABottom) att += 6;

            out.gc_71.push_back(att);
            out.gc_72.push_back(dim->getLineSpacingStyle() == RS_MTextData::AtLeast ? 1 : 2);
            out.gc_41.push_back(dim->getLineSpacingFactor());
            out.gc_42.push_back(dim->getFixedLength());

            switch (e->rtti()) {
                case RS2::EntityDimAligned: {
                    auto* da = static_cast<RS_DimAligned*>(e);
                    out.gc_70.push_back(1 + 32);
                    out.gc_13.push_back(da->getExtensionPoint1());
                    out.gc_14.push_back(da->getExtensionPoint2());
                    out.gc_100.push_back(QStringLiteral("AcDbAlignedDimension"));
                    break;
                }
                case RS2::EntityDimDiametric: {
                    auto* dr = static_cast<RS_DimDiametric*>(e);
                    out.gc_70.push_back(3 + 32);
                    out.gc_40.push_back(dr->getLeader());
                    out.gc_15.push_back(dim->getDefinitionPoint());
                    out.gc_100.push_back(QStringLiteral("AcDbDiametricDimension"));
                    break;
                }
                case RS2::EntityDimRadial: {
                    auto* dr = static_cast<RS_DimRadial*>(e);
                    out.gc_70.push_back(4 + 32);
                    out.gc_15.push_back(dim->getDefinitionPoint());
                    out.gc_40.push_back(dr->getLeader());
                    out.gc_100.push_back(QStringLiteral("AcDbRadialDimension"));
                    break;
                }
                case RS2::EntityDimAngular: {
                    auto* da = static_cast<RS_DimAngular*>(e);
                    if (da->getDefinitionPoint3() == da->getDefinitionPoint()) {
                        out.gc_70.push_back(5 + 32);
                        out.gc_13.push_back(da->getDefinitionPoint());
                        out.gc_14.push_back(da->getDefinitionPoint());
                        out.gc_15.push_back(da->getDefinitionPoint());
                    } else {
                        out.gc_70.push_back(2 + 32);
                        out.gc_13.push_back(da->getDefinitionPoint1());
                        out.gc_14.push_back(da->getDefinitionPoint2());
                        out.gc_15.push_back(da->getDefinitionPoint3());
                        out.gc_16.push_back(da->getDefinitionPoint4());
                    }
                    out.gc_100.push_back(QStringLiteral("AcDb3PointAngularDimension"));
                    break;
                }
                default: {
                    auto* dl = static_cast<RS_DimLinear*>(e);
                    out.gc_70.push_back(0 + 32);
                    out.gc_100.push_back(QStringLiteral("AcDbAlignedDimension"));
                    out.gc_13.push_back(dl->getExtensionPoint1());
                    out.gc_14.push_back(dl->getExtensionPoint2());
                    out.gc_50.push_back(dl->getAngle() * 180.0 / M_PI);
                    out.gc_52.push_back(dl->getOblique());
                    out.gc_100.push_back(QStringLiteral("AcDbRotatedDimension"));
                    break;
                }
            }
            break;
        }
        case RS2::EntityWipeout: {
            auto* w = static_cast<LC_Wipeout*>(e);
            out.etype = QStringLiteral("WIPEOUT");
            out.gc_100.push_back(QStringLiteral("AcDbWipeout"));
            out.gc_70.push_back(1);
            out.gc_71.push_back(2);
            for (const auto& v : w->getVertices()) {
                out.gc_14.push_back(v);
            }
            break;
        }
        case RS2::EntityParabola: {
            auto* p = static_cast<LC_Parabola*>(e);
            const auto& pd = p->getData();
            out.etype = QStringLiteral("PARABOLA");
            out.gc_100.push_back(QStringLiteral("AcDbSpline"));
            out.gc_70.push_back(8);
            out.gc_71.push_back(2);
            out.gc_73.push_back(3);
            for (const auto& cp : pd.m_controlPoints) {
                out.gc_10.push_back(cp);
            }
            out.gc_11.push_back(pd.m_vertex);
            out.gc_12.push_back(pd.m_focus);
            break;
        }
        case RS2::EntityHyperbola: {
            auto* hb = static_cast<LC_Hyperbola*>(e);
            const auto& hd = hb->getData();
            out.etype = QStringLiteral("HYPERBOLA");
            out.gc_100.push_back(QStringLiteral("AcDbSpline"));
            out.gc_10.push_back(hd.center);
            out.gc_11.push_back(hd.majorP);
            out.gc_40.push_back(hd.ratio);
            out.gc_41.push_back(hd.angle1);
            out.gc_42.push_back(hd.angle2);
            break;
        }
        case RS2::EntityHatch: {
            auto* h = static_cast<RS_Hatch*>(e);
            out.etype = QStringLiteral("HATCH");
            out.block = h->getPattern();
            out.gc_100.push_back(QStringLiteral("AcDbHatch"));
            if (!h->isSolid()) {
                out.gc_52.push_back(h->getAngle());
                out.gc_41.push_back(h->getScale());
            }
            out.gc_70.push_back(h->isSolid() ? 1 : 0);

            int loopCount = 0;
            for (RS_Entity* sub = h->firstEntity(RS2::ResolveNone);
                 sub; sub = h->nextEntity(RS2::ResolveNone))
            {
                if (sub->isContainer()) {
                    ++loopCount;
                    auto* loop = static_cast<RS_EntityContainer*>(sub);
                    int edgeCount = 0;
                    for (RS_Entity* edge = loop->firstEntity(RS2::ResolveNone);
                         edge; edge = loop->nextEntity(RS2::ResolveNone))
                    {
                        ++edgeCount;
                        out.gc_10.push_back(edge->getStartpoint());
                    }
                    out.gc_92.push_back(1);
                    out.gc_93.push_back(edgeCount);
                }
            }
            out.gc_91.push_back(loopCount);
            break;
        }
        case RS2::EntityImage: {
            auto* img = static_cast<RS_Image*>(e);
            out.etype = QStringLiteral("IMAGE");
            out.text = img->getFile();
            out.gc_100.push_back(QStringLiteral("AcDbRasterImage"));
            out.gc_10.push_back(img->getInsertionPoint());
            out.gc_11.push_back(img->getUVector());
            out.gc_12.push_back(img->getVVector());
            out.gc_13.push_back(RS_Vector(double(img->getWidth()), double(img->getHeight()), 0.0));
            out.gc_70.push_back(1);
            out.gc_280.push_back(0);
            out.gc_281.push_back(img->getBrightness());
            out.gc_282.push_back(img->getContrast());
            out.gc_283.push_back(img->getFade());
            out.gc_71.push_back(1);
            for (const auto& v : img->getCorners()) {
                out.gc_14.push_back(v);
            }
            break;
        }
        default:
            return false;
    }

    if (!appFilter.empty() && e->hasDrwExtData()) {
        bool matchAll = false;
        for (const auto& f : appFilter) {
            if (f == QStringLiteral("*")) {
                matchAll = true;
                break;
            }
        }

        QString currentApp;
        bool includeCurrent = false;
        for (const auto& var : e->getDrwExtData()) {
            if (!var) continue;
            if (var->code() == 1001 && var->type() == DRW_Variant::STRING && var->content.s) {
                currentApp = QString::fromStdString(*var->content.s);
                includeCurrent = matchAll;
                if (!includeCurrent) {
                    for (const auto& f : appFilter) {
                        if (currentApp.compare(f, Qt::CaseInsensitive) == 0) {
                            includeCurrent = true;
                            break;
                        }
                    }
                }
            }
            if (includeCurrent) {
                out.xdata.push_back(var);
            }
        }
    }

    return true;
}

bool RS_ScriptingApi::regapp(const QString &appName)
{
    if (appName.trimmed().isEmpty()) {
        return false;
    }
    static std::set<QString> registeredApps{QStringLiteral("ACAD")};
    registeredApps.insert(appName.toUpper());
    return true;
}


static std::map<QString, int>& tblNextState()
{
    static thread_local std::map<QString, int> state;
    return state;
}

static bool fillSymbolRecord(RS_Graphic *graphic, const QString &tbl, int idx, RS_ScriptingApiData &out)
{
    out = RS_ScriptingApiData();
    out.etype = tbl;

    if (tbl == "LAYER") {
        RS_LayerList* ll = graphic->getLayerList();
        if (!ll || idx < 0 || idx >= static_cast<int>(ll->count())) return false;
        RS_Layer* l = ll->at(idx);
        if (!l) return false;
        int flags = 0;
        if (l->isFrozen()) flags |= 1;
        if (l->isLocked()) flags |= 4;
        int exact_rgb = -1;
        RS_Pen pen = l->getPen();
        out.layer = l->getName();
        out.linetype = LC_LineTypeNames::lineTypeToName(pen.getLineType());
        out.gc_70.push_back(flags);
        out.gc_62.push_back(LC_ColorNumbers::colorToNumber(pen.getColor(), &exact_rgb));
        return true;
    }
    else if (tbl == "BLOCK") {
        RS_BlockList* bl = graphic->getBlockList();
        if (!bl || idx < 0 || idx >= static_cast<int>(bl->count())) return false;
        RS_Block* b = bl->at(idx);
        if (!b) return false;
        out.block = b->getName();
        out.gc_70.push_back(0);
        out.gc_10.push_back(b->getBasePoint());
        if (RS_Entity* first = b->firstEntity(RS2::ResolveNone)) {
            out.handle = QString::fromStdString(RS_SCRIPTINGAPI->getEntityName(first->getId()));
        }
        return true;
    }
    else if (tbl == "LTYPE") {
        if (idx < 0 || idx >= static_cast<int>(graphic->countLineTypes())) return false;
        LC_LineType* lt = graphic->lineTypeAt(static_cast<unsigned int>(idx));
        if (!lt) return false;
        out.block = lt->name;
        out.text = lt->description;
        out.gc_70.push_back(0);
        out.gc_72.push_back(65);
        out.gc_73.push_back(static_cast<int>(lt->pattern.size()));
        double totalLen = 0.0;
        for (double dash : lt->pattern) {
            totalLen += std::abs(dash);
            out.gc_40.push_back(dash);
        }
        out.gc_41.push_back(totalLen);
        return true;
    }
    else if (tbl == "STYLE") {
        LC_TextStyleList* tsl = graphic->getTextStyleList();
        if (!tsl || idx < 0 || idx >= static_cast<int>(tsl->count())) return false;
        LC_TextStyle* ts = tsl->at(static_cast<unsigned int>(idx));
        if (!ts) return false;
        out.block = ts->getName();
        out.style = ts->getFontName();
        out.gc_70.push_back(static_cast<int>(ts->getFlags()));
        out.gc_40.push_back(ts->getFixedTextHeight());
        out.gc_41.push_back(ts->getWidthFactor());
        out.gc_50.push_back(ts->getObliqueAngle());
        out.gc_71.push_back(ts->getGenFlag());
        out.gc_42.push_back(ts->getLastHeight());
        return true;
    }
    else if (tbl == "DIMSTYLE") {
        LC_DimStylesList* dsl = graphic->getDimStyleList();
        const auto* styles = dsl ? dsl->getStylesList() : nullptr;
        if (!styles || idx < 0 || idx >= styles->size()) return false;
        LC_DimStyle* ds = styles->at(idx);
        if (!ds) return false;
        out.block = ds->getName();
        out.gc_70.push_back(0);
        out.gc_40.push_back(ds->scaling()->scale());
        out.gc_41.push_back(ds->arrowhead()->size());
        out.gc_42.push_back(ds->extensionLine()->distanceFromOriginPoint());
        out.gc_44.push_back(ds->extensionLine()->distanceBeyondDimLine());
        return true;
    }
    else if (tbl == "UCS") {
        LC_UCSList* ul = graphic->getUCSList();
        if (!ul || idx < 0 || idx >= static_cast<int>(ul->count())) return false;
        LC_UCS* u = ul->at(static_cast<unsigned int>(idx));
        if (!u) return false;
        out.block = u->getName();
        out.gc_70.push_back(0);
        out.gc_10.push_back(u->getOrigin());
        out.gc_11.push_back(u->getXAxis());
        out.gc_12.push_back(u->getYAxis());
        out.gc_71.push_back(u->getOrthoType());
        return true;
    }
    else if (tbl == "VIEW") {
        LC_ViewList* vl = graphic->getViewList();
        if (!vl || idx < 0 || idx >= static_cast<int>(vl->count())) return false;
        LC_View* v = vl->at(static_cast<unsigned int>(idx));
        if (!v) return false;
        out.block = v->getName();
        out.gc_70.push_back(v->getFlags());
        out.gc_40.push_back(v->getSize().y);
        out.gc_41.push_back(v->getSize().x);
        out.gc_10.push_back(v->getCenter());
        out.gc_11.push_back(v->getViewDirection());
        out.gc_12.push_back(v->getTargetPoint());
        out.gc_42.push_back(v->getLensLen());
        out.gc_50.push_back(v->getTwistAngle());
        return true;
    }

    return false;
}

bool RS_ScriptingApi::tblsearch(const QString &tableName, const QString &symbolName, bool setNext, RS_ScriptingApiData &outData)
{
    RS_Graphic* graphic = getGraphic();
    if (!graphic) {
        return false;
    }

    const QString tbl = tableName.toUpper();
    RS_ScriptingApiData candidate;
    for (int i = 0; fillSymbolRecord(graphic, tbl, i, candidate); ++i) {
        const QString recName = (tbl == "LAYER") ? candidate.layer : candidate.block;
        if (recName.compare(symbolName, Qt::CaseInsensitive) == 0) {
            if (setNext) {
                tblNextState()[tbl] = i + 1;
            }
            outData = candidate;
            return true;
        }
    }
    return false;
}

bool RS_ScriptingApi::tblnext(const QString &tableName, bool rewind, RS_ScriptingApiData &outData)
{
    RS_Graphic* graphic = getGraphic();
    if (!graphic) {
        return false;
    }

    const QString tbl = tableName.toUpper();
    int& idx = tblNextState()[tbl];
    if (rewind) {
        idx = 0;
    }

    if (!fillSymbolRecord(graphic, tbl, idx, outData)) {
        idx = 0;
        return false;
    }
    ++idx;
    return true;
}


std::vector<std::string> RS_ScriptingApi::getPatternNames() const
{
    std::vector<std::string> names;
    if (!RS_PATTERNLIST) {
        return names;
    }
    for (const auto& p : *RS_PATTERNLIST) {
        names.push_back(p.first.toStdString());
    }
    std::sort(names.begin(), names.end());
    return names;
}


bool RS_ScriptingApi::runScript(const QString &path)
{
    RS_Script script(QString(), path);
    return script.run();
}

#endif // DEVELOPER
