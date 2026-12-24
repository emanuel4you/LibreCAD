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

#include "texteditor.h"

#include <QApplication>
#include <QDebug>
#include <QMessageBox>
#include <QFileDialog>
#include <QPainter>
#include <QTextBlock>
#include <QtPrintSupport/qtprintsupportglobal.h>
#include <QPrintDialog>
#include <QPrinter>
#include <QDir>
#include <QRect>

TextEditor::TextEditor(QWidget *parent, const QString& fileName)
    : QPlainTextEdit(parent)
    , m_lineNumberWidget(new LineNumberWidget(this))
    , m_fileName(fileName)
    , m_firstSave(false)
{
    setStyleSheet("QPlainTextEdit { border: 0.1ex solid green; border-radius: 0.1em; }");
    setViewportMargins(36, 0, 0, 0);
    highlightCurrentLine();

    connect(this, &QPlainTextEdit::updateRequest, this, &TextEditor::updateLineNumber);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &TextEditor::highlightCurrentLine);
    connect(this, &QPlainTextEdit::blockCountChanged, this, &TextEditor::updateLineNumberMargin);

    load(m_fileName);
}

void TextEditor::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
    {
        QTextCursor cursor = textCursor();
        QString currentLine = cursor.block().text();
        int posInBlock = cursor.positionInBlock();
        QString textBeforeCursor = currentLine.left(posInBlock);

        QPlainTextEdit::keyPressEvent(event);

        if (currentLine.isEmpty()) {
            return;
        }

        // Bestehende Einrückung der aktuellen Zeile übernehmen
        for (QChar c : currentLine) {
            if (c == ' ') {
                insertPlainText(" ");
            } else if (c == '\t') {
                insertPlainText("    ");
            } else {
                break;
            }
        }

        // Zusätzliche Einrückung für Python nach ":"
        if (m_fileName.endsWith(".py") && textBeforeCursor.trimmed().endsWith(':')) {
            insertPlainText("    ");
        }

        // Zusätzliche Einrückung für Lisp nach offenen Klammern "("
        if (m_fileName.endsWith(".lsp") ||
            m_fileName.endsWith(".lisp") ||
            m_fileName.endsWith(".mal"))
        {
            int openParens = 0;
            for (QChar c : textBeforeCursor) {
                if (c == '(') openParens++;
                else if (c == ')') openParens--;
            }
            for (int i = 0; i < openParens; ++i) {
                insertPlainText("    ");
            }
        }
        return;
    }
    case Qt::Key_Tab:
    {
        insertPlainText("    ");
        return;
    }
    default:
        QPlainTextEdit::keyPressEvent(event);
    }
}

TextEditor::~TextEditor()
{
    removeHighlighter();
}

void TextEditor::lineNumberPaintEvent(QPaintEvent *e)
{
    QTextBlock block = firstVisibleBlock();
    QPainter painter(m_lineNumberWidget);

    painter.fillRect(e->rect().x() + 1,
                     e->rect().y() + 1,
                     e->rect().width() - 1,
                     e->rect().height() - 1,
                     QColor(240, 240, 240));

    painter.setPen(QColor(80, 80, 80));

    int top    = static_cast<int>(blockBoundingGeometry(block).translated(contentOffset()).top()) + 1;
    int bottom = top + static_cast<int>(blockBoundingGeometry(block).height());

    while (block.isValid() && top <= e->rect().bottom())
    {
        int lineNumber = block.blockNumber();
        int lineHeight = static_cast<int>(blockBoundingGeometry(block).height());
        if (!block.next().isValid()) {
            lineHeight -= 4;
        }
        QRect rect(-4, top, getLineNumberWidth(), lineHeight);
        QFont font = painter.font();
        font.setPointSize(9);
        painter.setFont(font);
        painter.drawText(rect, Qt::AlignRight | Qt::AlignVCenter, QString::number(lineNumber + 1));

        block  = block.next();
        top    = bottom;
        bottom = top + static_cast<int>(blockBoundingGeometry(block).height());
    }

    QPen pen;
    pen.setWidth(1);
    pen.setColor(QColor(220, 220, 220));

    painter.setPen(pen);
    painter.drawLine(e->rect().width() - 1,
                     e->rect().y() + 1,
                     e->rect().width() - 1,
                     contentsRect().height() - 1);
}

void TextEditor::load(QString fileName)
{
    removeHighlighter();

    if (fileName == "*librepad") {
        m_fileName = tr("unnamed.txt");
        setFont(QFont("Monospace", 10));
        setPlainText("");
        document()->setModified(false);
        emit documentChanged();
        return;
    }

    if (fileName == "*librelisp") {
        m_fileName = tr("unnamed.lsp");
        setFont(QFont("Monospace", 10));
        setPlainText("");
        initHighlighter();
        document()->setModified(false);
        emit documentChanged();
        return;
    }

    if (fileName == "*librepython") {
        m_fileName = tr("unnamed.py");
        setFont(QFont("Monospace", 10));
        setPlainText("");
        initHighlighter();
        document()->setModified(false);
        emit documentChanged();
        return;
    }

    QFile file(fileName);
    if (!file.exists()) {
        QMessageBox::warning(this, tr("Warning"), tr("File not found: ") + fileName);
        return;
    }

    if (!file.open(QIODevice::ReadOnly | QFile::Text)) {
        QMessageBox::critical(this, tr("Critical"), tr("Cannot read file: ") + file.errorString());
        return;
    }

    QString text = QString::fromUtf8(file.readAll());
    file.close();
    setPlainText(text);
    initHighlighter();
    setFirstSave(true);
    document()->setModified(false);
    emit documentChanged();
}

void TextEditor::save()
{
    if (!firstSave()) {
        saveAs();
        return;
    }

    QFile file(m_fileName);
    if (!file.open(QFile::WriteOnly | QFile::Truncate)) {
        QMessageBox::critical(this, tr("Critical"), tr("Cannot write file: ") + file.errorString());
        return;
    }

    QString content = toPlainText();
    if (!content.endsWith('\n')) {
        content += '\n';
    }
    file.write(content.toUtf8());
    file.close();
    document()->setModified(false);
    emit documentChanged();
}

void TextEditor::saveAs()
{
    QString content = toPlainText();
    if (!content.endsWith('\n')) {
        content += '\n';
    }
    saveFileContent(content.toUtf8(), fileName());
}

void TextEditor::saveFileContent(const QByteArray &fileContent, const QString &fileNameHint)
{
    QFileDialog dialog(this);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.selectFile(fileNameHint);

    if (dialog.exec() == QDialog::Accepted && !dialog.selectedFiles().isEmpty()) {
        const QString selectedPath = dialog.selectedFiles().first();
        QFile selectedFile(selectedPath);
        if (selectedFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            selectedFile.write(fileContent);
            selectedFile.close();
            setFirstSave(true);
            m_fileName = selectedPath;
            removeHighlighter();
            initHighlighter();
            document()->setModified(false);
            emit documentChanged();
        } else {
            QMessageBox::critical(this, tr("Critical"), tr("Cannot write file: ") + selectedFile.errorString());
        }
    }
}

void TextEditor::reload()
{
    if (!firstSave()) {
        saveAs();
        return;
    }
    QFile file(m_fileName);
    if (!file.open(QIODevice::ReadOnly | QFile::Text)) {
        return;
    }
    QString text = QString::fromUtf8(file.readAll());
    file.close();
    removeHighlighter();
    initHighlighter();
    setPlainText(text);
    document()->setModified(false);
    emit documentChanged();
}

void TextEditor::printer()
{
    if (m_fileName.isEmpty()) {
        return;
    }
    QPrinter printer;
    QPrintDialog dialog(&printer, this);
    if (dialog.exec() == QDialog::Rejected) {
        return;
    }
    print(&printer);
}

void TextEditor::updateLineNumber(const QRect &rect, int dy)
{
    if (dy != 0) {
        m_lineNumberWidget->scroll(0, dy);
    } else {
        m_lineNumberWidget->update(0, rect.y(), getLineNumberWidth(), rect.height());
    }
}

void TextEditor::resizeEvent(QResizeEvent *e)
{
    QPlainTextEdit::resizeEvent(e);
    m_lineNumberWidget->setGeometry(0, 0, getLineNumberWidth(), contentsRect().height());
}

void TextEditor::highlightCurrentLine()
{
    QList<QTextEdit::ExtraSelection> extraSelections;

    QTextEdit::ExtraSelection selection;
    selection.format.setBackground(QColor(248, 247, 246));
    selection.format.setProperty(QTextFormat::FullWidthSelection, true);
    selection.cursor = textCursor();

    extraSelections.append(selection);
    setExtraSelections(extraSelections);
}

void TextEditor::updateLineNumberMargin()
{
    setViewportMargins(getLineNumberWidth(), 0, 0, 0);
}

int TextEditor::getLineNumberWidth()
{
    int width = 4 + QString::number(blockCount()).length() * fontMetrics().horizontalAdvance('0');
    return qMax(36, width);
}

LineNumberWidget::LineNumberWidget(TextEditor *editor)
    : QWidget(editor)
    , m_editor(editor)
{
}

void TextEditor::initHighlighter()
{
    if (m_fileName.endsWith(".lsp") ||
        m_fileName.endsWith(".lisp") ||
        m_fileName.endsWith(".mal"))
    {
        m_lispHighlighter = new LispHighlighter(document());
        m_lispHighlighter->rehighlight();
    }
    else if (m_fileName.endsWith(".dcl"))
    {
        m_dclHighlighter = new DclHighlighter(document());
        m_dclHighlighter->rehighlight();
    }
    else if (m_fileName.endsWith(".py"))
    {
        m_pythonHighlighter = new PythonHighlighter(document());
        m_pythonHighlighter->rehighlight();
    }
}

void TextEditor::removeHighlighter()
{
    delete m_lispHighlighter;
    m_lispHighlighter = nullptr;

    delete m_dclHighlighter;
    m_dclHighlighter = nullptr;

    delete m_pythonHighlighter;
    m_pythonHighlighter = nullptr;
}

void LineNumberWidget::paintEvent(QPaintEvent *event)
{
    if (m_editor) {
        m_editor->lineNumberPaintEvent(event);
    }
}

#endif // DEVELOPER
