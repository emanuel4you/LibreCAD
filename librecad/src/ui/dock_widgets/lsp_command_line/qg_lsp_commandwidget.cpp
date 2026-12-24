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
#include "qg_lsp_commandwidget.h"

#include <algorithm>

#include <QAction>
#include <QDockWidget>
#include <QKeyEvent>
#include <QFileDialog>
#include <QSettings>

#include "lc_application.h"
#include "qc_applicationwindow.h"
#include "qg_actionhandler.h"
#include "rs_commandevent.h"
#include "rs_commands.h"
#include "rs_debug.h"
#include "rs_settings.h"
#include "rs_system.h"
#include "rs_utility.h"

/*
 *  Constructs a QG_Lsp_CommandWidget as a child of 'parent', with the
 *  name 'name' and widget flags set to 'f'.
 */
QG_Lsp_CommandWidget::QG_Lsp_CommandWidget(QG_ActionHandler *action_handler, QWidget* parent, const char* name, Qt::WindowFlags fl)
    : QWidget(parent, fl)
    , m_actionHandler(action_handler)
{
    setObjectName(name);
    setupUi(this);
    connect(leCommand, &QG_Lsp_CommandEdit::command, this, &QG_Lsp_CommandWidget::handleCommand);
    connect(leCommand, &QG_Lsp_CommandEdit::escape, this, &QG_Lsp_CommandWidget::escape);
    connect(leCommand, &QG_Lsp_CommandEdit::focusOut, this, &QG_Lsp_CommandWidget::setNormalMode);
    connect(leCommand, &QG_Lsp_CommandEdit::focusIn, this, &QG_Lsp_CommandWidget::setCommandMode);
    connect(leCommand, &QG_Lsp_CommandEdit::spacePressed, this, &QG_Lsp_CommandWidget::spacePressed);
    connect(leCommand, &QG_Lsp_CommandEdit::tabPressed, this, &QG_Lsp_CommandWidget::tabPressed);
    connect(leCommand, &QG_Lsp_CommandEdit::clearCommandsHistory, teHistory, &CommandHistory::clear);
    connect(leCommand, &QG_Lsp_CommandEdit::message, this, &QG_Lsp_CommandWidget::appendHistory);
    connect(leCommand, &QG_Lsp_CommandEdit::keycode, this, &QG_Lsp_CommandWidget::handleKeycode);

    auto a1 = new QAction(QObject::tr("Keycode mode"), this);
    a1->setObjectName("keycode_action");
    a1->setCheckable(true);
    connect(a1, &QAction::toggled, this, &QG_Lsp_CommandWidget::setKeycodeMode);
    options_button->addAction(a1);

    if (LC_GET_ONE_BOOL("Widgets","KeycodeMode", false)){
        leCommand->m_keycode_mode = true;
        a1->setChecked(true);
    }

    auto a2 = new QAction(QObject::tr("Load lisp file"), this);
    connect(a2, &QAction::triggered, this, &QG_Lsp_CommandWidget::chooseCommandFile);
    options_button->addAction(a2);

    auto a3 = new QAction(QObject::tr("Paste multiple commands"), this);
    connect(a3, &QAction::triggered, leCommand, &QG_Lsp_CommandEdit::modifiedPaste);
    options_button->addAction(a3);

    options_button->setStyleSheet("QToolButton::menu-indicator { image: none; }");

    // For convenience of re-docking a floating command widget. Without this button,
    // the title bar may not have a "dock" button.
    // The m_docking button allows user to re-dock the command widget
    m_docking = new QAction(tr("Dock"), this);
    addAction(m_docking);
    connect(m_docking, &QAction::triggered, this, &QG_Lsp_CommandWidget::dockingButtonTriggered);

    options_button->addAction(m_docking);
    teHistory->setText(RS_LISP->Lisp_GetVersionString());
    Lisp_CommandEdit = leCommand;
}

/*
 *  Destroys the object and frees any allocated resources
 */
QG_Lsp_CommandWidget::~QG_Lsp_CommandWidget(){
    if (auto action = findChild<QAction*>("keycode_action")) {
        LC_SET_ONE("Widgets", "KeycodeMode", action->isChecked());
    }
    if (Lisp_CommandEdit == leCommand) {
        Lisp_CommandEdit = nullptr;
    }
}

/*
 *  Sets the strings of the subwidgets using the current
 *  language.
 */
void QG_Lsp_CommandWidget::languageChange(){
    retranslateUi(this);
}

bool QG_Lsp_CommandWidget::eventFilter(QObject */*obj*/, QEvent *event){
    if (event != nullptr && event->type() == QEvent::KeyPress) {
        auto e=static_cast<QKeyEvent*>(event);

        int key {e->key()};
        switch(key) {
        case Qt::Key_Return:
        case Qt::Key_Enter:
            if(!leCommand->text().size())
                return false;
            else
                break;
        case Qt::Key_Escape:
            return false;
        case Qt::Key_Space:
            if (!hasFocus() && LC_GET_BOOL("Keyboard/ToggleFreeSnapOnSpace", false)) {
                // do not take focus here
                spacePressed();
                e->accept();
                return true;
            }
            break;
        default:
            break;
        }

        //detect Ctl- Alt- modifier, but not Shift
        //This should avoid filtering shortcuts, such as Ctl-C
        Qt::KeyboardModifiers  modifiers {e->modifiers()};
        if ( !(Qt::GroupSwitchModifier == modifiers && Qt::Key_At == key) // let '@' key pass for relative coords
          && modifiers != Qt::KeypadModifier
          && modifiers & (Qt::KeyboardModifierMask ^ Qt::ShiftModifier)) {
            return false;
        }

        this->setFocus();
        QApplication::postEvent(leCommand, e->clone());
        e->accept();

        return true;
    }

    return false;
}

void QG_Lsp_CommandWidget::setFocus(){
    if (!isActiveWindow())
        activateWindow();

    auto newEvent = new QFocusEvent(QEvent::FocusIn);
	QApplication::postEvent(leCommand, newEvent);
    leCommand->setFocus();
}

void QG_Lsp_CommandWidget::setCommand(const QString& cmd) {
    if (cmd.isEmpty()) {
        lCommand->setText(tr("Enter Lisp Command:"));
    }
    else {
        if (!cmd.endsWith(":")){
            lCommand->setText(cmd+":");
        }
        else{
            lCommand->setText(cmd);
        }
    }
}

void QG_Lsp_CommandWidget::setInput(const QString& cmd) {
    leCommand->setText(cmd);
    leCommand->setFocus();
}

void QG_Lsp_CommandWidget::appendHistory(const QString& msg) {
    teHistory->append(msg);
}

void QG_Lsp_CommandWidget::handleCommand(QString cmd)
{
    cmd = cmd.simplified();
    bool isAction=false;
    if (!cmd.isEmpty()) {
        appendHistory(cmd);
    }

    if (m_actionHandler) {
        isAction= m_actionHandler->command(cmd);
    }

    if (!isAction && !cmd.isEmpty() && !(cmd.contains(',') || cmd.at(0)=='@')) {
       appendHistory(tr("Unknown command: %1").arg(cmd));
    }

    leCommand->setText("");
}

void QG_Lsp_CommandWidget::spacePressed() {
    if (m_actionHandler)
        m_actionHandler->command({});
}
// fixme - review ouptput to command widget
//fixme - add generic help command (as TAB for empy)

void QG_Lsp_CommandWidget::tabPressed() {
    if (m_actionHandler) {
        QString typed = leCommand->text();

        // check current command:
        QStringList choices = m_actionHandler->getAvailableCommands();
        if (choices.empty()) {
            choices = RS_COMMANDS->complete(typed);
        }

        QStringList reducedChoices;
        std::copy_if(choices.cbegin(), choices.cend(), std::back_inserter(reducedChoices), [&typed](const QString& cmd) {
            return typed.isEmpty() || cmd.startsWith(typed, Qt::CaseInsensitive);
        });

        // command found:
        if (reducedChoices.count()==1) {
            leCommand->setText(reducedChoices.first());
        }
        else if (!reducedChoices.isEmpty()) {
            const QString proposal = getRootCommand(reducedChoices, typed);
            appendHistory(reducedChoices.join(", "));
            const QString aliasFile = RS_Commands::getAliasFile();
            if (!aliasFile.isEmpty())
                appendHistory(tr("Command Alias File: %1").arg(aliasFile));
            leCommand -> setText(proposal);
        }
    }
}

void QG_Lsp_CommandWidget::escape() {
    //leCommand->clearFocus();
    if (m_actionHandler) {
        m_actionHandler->command(QString(tr("escape", "escape, go back from action steps")));
    }
}

void QG_Lsp_CommandWidget::setActionHandler(QG_ActionHandler* ah) {
    m_actionHandler = ah;
}

void QG_Lsp_CommandWidget::setCommandMode() {
    QPalette palette;
    palette.setColor(lCommand->foregroundRole(), Qt::blue);
    lCommand->setPalette(palette);
}

void QG_Lsp_CommandWidget::setNormalMode() {
    QPalette palette;
    palette.setColor(lCommand->foregroundRole(), Qt::black);
    lCommand->setPalette(palette);
}

QString QG_Lsp_CommandWidget::getRootCommand( const QStringList & cmdList, const QString & typed ) {
	//do we have to check for empty cmdList?
	if(cmdList.empty()) return QString();

	//find the shortest string in cmdList
	auto const& shortestString = * std::min_element(cmdList.begin(), cmdList.end(),
													[](QString const& a, QString const& b) -> bool
			{
				return a.size() < b.size();
			}
			);
	int const lengthShortestString = shortestString.size();

	// Now we parse the cmdList list, character of each item by character.
	int low = typed.length();
	int high = lengthShortestString + 1;

    while(high > low + 1) {
		int mid = (high + low)/2;
		bool common = true;

		QString const& proposal = shortestString.left(mid);
        for(auto const& substring: cmdList) {
            if(!substring.startsWith(proposal)) {
                common = false;
                break;
            }
        }
        if(common) {
            low = mid;
        }
        else {
            high = mid;
        }
    }

    // As we assign just before mid value to low (if strings are common), we can use it as parameter for left.
    // If not common -> low value does not changes, even if escaping from the while. This avoids weird behaviors like continuing completion when pressing tab.
	return shortestString.left(low);

}

void QG_Lsp_CommandWidget::chooseCommandFile()
{
    QString selfilter = tr("AutoLisp (*.lsp)");
    QString path = QFileDialog::getOpenFileName(
        this,
        tr("Run file"),
        QApplication::applicationDirPath(),
        tr("Lisp files (*.lsp *.lisp *.mal);;AutoLisp (*.lsp);;Mal (*.mal)" ),
        &selfilter
    );

    if (!path.isEmpty())
    {
        leCommand->runFile(path);
    }
}

void QG_Lsp_CommandWidget::handleKeycode(QString code)
{
    if (m_actionHandler && m_actionHandler->keycode(code))
    {
        leCommand->clear();
    }
}

void QG_Lsp_CommandWidget::setKeycodeMode(bool state)
{
    leCommand->m_keycode_mode = state;
}

void QG_Lsp_CommandWidget::dockingButtonTriggered(bool /*docked*/)
{
    auto* cmd_dockwidget = qobject_cast<QDockWidget*>(parentWidget());
    if (!cmd_dockwidget && QC_ApplicationWindow::getAppWindow()) {
        cmd_dockwidget = QC_ApplicationWindow::getAppWindow()->findChild<QDockWidget*>("lsp_command_dockwidget");
    }
    if (!cmd_dockwidget) {
        return;
    }
    cmd_dockwidget->setFloating(!cmd_dockwidget->isFloating());
    m_docking->setText(cmd_dockwidget->isFloating() ? tr("Dock") : tr("Float"));
    setWindowTitle(cmd_dockwidget->isFloating() ? tr("Lisp Command Line") : tr("Lisp Cmd"));
}

#endif // DEVELOPER
