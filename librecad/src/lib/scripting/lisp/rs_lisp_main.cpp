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

#include "rs_lisp_main.h"
#include "rs_lisp_lcl.h"
#include "rs_lisp_env.h"
#include "rs_lisp_types.h"

#include <iostream>
#include <filesystem>
#include <algorithm>
#include <cctype>

#include <QDebug>
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidgetItem>
#include <QKeySequence>
#include <QShortcut>

static constexpr int MAX_FUNC = 22;

static const char* lclEvalFunctionTable[MAX_FUNC] = {
    "and",
    "def!",
    "defun",
    "defmacro!",
    "do",
    "fn*",
    "foreach",
    "if",
    "lambda",
    "let*",
    "not",
    "or",
    "progn",
    "quasiquote",
    "quote",
    "repeat",
    "set",
    "setq",
    "trace",
    "try*",
    "untrace",
    "while",
};

bool traceDebug = false;
static bool debugEvalEnabled = false;

int lisp_error = 0;
QG_Lsp_CommandEdit *Lisp_CommandEdit = nullptr;

std::vector<const lclGui*> dclTiles;

lclValuePtr READ(const String& input);
String PRINT(lclValuePtr ast);
String strToUpper(String s);

static void installFunctions(lclEnvPtr env);
static void installEvalCore(lclEnvPtr env);
static void checkForAlias(const String& com);
static void makeArgv(lclEnvPtr env, int argc, char* argv[]);
static String safeRep(const String& input, lclEnvPtr env);
static lclValuePtr quasiquote(lclValuePtr obj);

// Prüft auf c[ad]+r (z.B. cadr, caddr) ohne Regex-Overhead
static bool isCadrAccessor(const String& sym)
{
    if (sym.size() < 4 || sym.front() != 'c' || sym.back() != 'r') {
        return false;
    }
    for (size_t i = 1; i < sym.size() - 1; ++i) {
        if (sym[i] != 'a' && sym[i] != 'd') {
            return false;
        }
    }
    return true;
}

const char *Lisp_GetVersion()
{
    return LISP_VERSION_STR;
}

int LispRun_SimpleString(const char *command)
{
    String out = safeRep(command, replEnv);
    if (!out.empty() && !lisp_error) {
        std::cout << out << std::endl;
        fflush(stdout);
        return EXIT_SUCCESS;
    }
    lisp_error = 0;
    return EXIT_FAILURE;
}

int LispRun_SimpleFile(const char *filename)
{
    String escapedFile = escape(filename);
    const String out = safeRep(STRF("(load-file %s)", escapedFile.c_str()), replEnv);
    if (!out.empty() && !lisp_error) {
        std::cout << out << std::endl;
        fflush(stdout);
        return EXIT_SUCCESS;
    }
    lisp_error = 0;
    return EXIT_FAILURE;
}

const std::string Lisp_EvalFile(const char *filename)
{
    String escapedFile = escape(filename);
    return safeRep(STRF("(load-file %s)", escapedFile.c_str()), replEnv);
}

const std::string Lisp_EvalString(const String& input)
{
    return safeRep(input.c_str(), replEnv);
}

int Lisp_GetError()
{
    return lisp_error;
}

void Lisp_FreeError()
{
    lisp_error = 0;
}

int Lisp_Initialize(int argc, char* argv[])
{
    installCore(replEnv);
    installEvalCore(replEnv);
    installFunctions(replEnv);
    makeArgv(replEnv, argc, argv);
    if (argc > 1) {
        String filename = escape(argv[1]);
        safeRep(STRF("(load-file %s)", filename.c_str()), replEnv);
        return 0;
    }
    return 0;
}

static String safeRep(const String& input, lclEnvPtr env)
{
    try {
        return rep(input, env);
    }
    catch (lclEmptyInputException&) {
        return String();
    }
    catch (lclValuePtr& mv) {
        return "Error: " + mv->print(true);
    }
    catch (String& s) {
        return "Error: " + s;
    }
}

static void makeArgv(lclEnvPtr env, int argc, char* argv[])
{
    lclValueVec* args = new lclValueVec();
    args->reserve(argc);
    for (int i = 0; i < argc; i++) {
        args->push_back(lcl::string(argv[i]));
    }
    env->set("*ARGV*", lcl::list(args));
}

String rep(const String& input, lclEnvPtr env)
{
    return PRINT(EVAL(READ(input), env));
}

lclValuePtr READ(const String& input)
{
    return readStr(input);
}

lclValuePtr EVAL(lclValuePtr ast, lclEnvPtr env)
{
    if (!env) {
        env = replEnv;
    }

    try {
        while (true)
        {
            if (debugEvalEnabled) {
                std::cout << "EVAL: " << PRINT(ast) << "\n";
            }

            if (traceDebug) {
                std::cout << "TRACE: " << PRINT(ast) << std::endl;
            }

            const lclList* list = DYNAMIC_CAST(lclList, ast);
            if (!list || (list->count() == 0)) {
                return ast->eval(env);
            }

            // Nicht-leere Liste auswerten: Zuerst Special Forms prüfen
            if (const lclSymbol* symbol = DYNAMIC_CAST(lclSymbol, list->item(0))) {
                const String& special = symbol->value();

                const lclEnvPtr traceEnv = shadowEnv->find(strToUpper(special));
                if (traceEnv && traceEnv->get(strToUpper(special))->print(true) != "nil") {
                    traceDebug = true;
                    std::cout << "TRACE: " << PRINT(ast) << std::endl;
                }
                int argCount = list->count() - 1;

                if (special == "and") {
                    checkArgsAtLeast("and", 2, argCount);
                    for (int i = 1; i <= argCount; i++) {
                        if (!EVAL(list->item(i), env)->isTrue()) {
                            return lcl::falseValue(); // Short-Circuit
                        }
                    }
                    return lcl::trueValue();
                }

                if (isCadrAccessor(special)) {
                    checkArgsIs(special.c_str(), 1, argCount);
                    lclValuePtr current = EVAL(list->item(1), env);

                    // Von rechts nach links (innen nach außen) traversieren
                    for (size_t i = special.size() - 2; i >= 1; --i) {
                        if (current == lcl::nilValue()) {
                            return lcl::nilValue();
                        }
                        const lclList* currList = VALUE_CAST(lclList, current);
                        if (currList->isEmpty()) {
                            return lcl::nilValue();
                        }
                        if (special[i] == 'a') {
                            current = currList->item(0); // car
                        } else {
                            current = currList->rest();    // cdr
                        }
                    }
                    return current;
                }

                if (special == "debug-eval") {
                    checkArgsIs("debug-eval", 1, argCount);
                    debugEvalEnabled = EVAL(list->item(1), env)->isTrue();
                    env->set("DEBUG-EVAL", debugEvalEnabled ? lcl::trueValue() : lcl::falseValue());
                    return debugEvalEnabled ? lcl::trueValue() : lcl::falseValue();
                }

                if (special == "def!") {
                    checkArgsIs("def!", 2, argCount);
                    const lclSymbol* id = VALUE_CAST(lclSymbol, list->item(1));
                    return env->set(id->value(), EVAL(list->item(2), env));
                }

                if (special == "defmacro!") {
                    checkArgsIs("defmacro!", 2, argCount);
                    const lclSymbol* id = VALUE_CAST(lclSymbol, list->item(1));
                    lclValuePtr body = EVAL(list->item(2), env);
                    const lclLambda* lambda = VALUE_CAST(lclLambda, body);
                    return env->set(id->value(), lcl::macro(*lambda));
                }

                if (special == "defun") {
                    checkArgsAtLeast("defun", 3, argCount);

                    const lclSymbol* id = VALUE_CAST(lclSymbol, list->item(1));
                    const lclSequence* bindings = VALUE_CAST(lclSequence, list->item(2));
                    StringVec params;
                    params.reserve(bindings->count());
                    for (int i = 0; i < bindings->count(); i++) {
                        const lclSymbol* sym = VALUE_CAST(lclSymbol, bindings->item(i));
                        params.push_back(sym->value());
                    }

                    // AST direkt ohne String-Re-Parsing bauen
                    lclValueVec* bodyVec = new lclValueVec();
                    bodyVec->reserve(argCount - 1);
                    bodyVec->push_back(lcl::symbol("do"));
                    for (int i = 3; i <= argCount; i++) {
                        bodyVec->push_back(list->item(i));
                    }
                    lclValuePtr body = lcl::list(bodyVec);

                    checkForAlias(id->value());
                    return env->set(id->value(), lcl::lambda(params, body, env));
                }

                if (special == "do" || special == "progn") {
                    checkArgsAtLeast(special.c_str(), 1, argCount);

                    for (int i = 1; i < argCount; i++) {
                        EVAL(list->item(i), env);
                    }
                    ast = list->item(argCount);
                    continue; // TCO
                }

                if (special == "fn*" || special == "lambda") {
                    checkArgsIs(special.c_str(), 2, argCount);

                    const lclSequence* bindings = VALUE_CAST(lclSequence, list->item(1));
                    StringVec params;
                    params.reserve(bindings->count());
                    for (int i = 0; i < bindings->count(); i++) {
                        const lclSymbol* sym = VALUE_CAST(lclSymbol, bindings->item(i));
                        params.push_back(sym->value());
                    }
                    return lcl::lambda(params, list->item(2), env);
                }

                if (special == "foreach") {
                    checkArgsIs("foreach", 3, argCount);
                    const lclSymbol* sym = VALUE_CAST(lclSymbol, list->item(1));
                    lclSequence* each = VALUE_CAST(lclSequence, EVAL(list->item(2), env));

                    lclEnvPtr inner(new lclEnv(env));
                    inner->set(sym->value(), lcl::nilValue());
                    int count = each->count();
                    lclValuePtr result = lcl::nilValue();
                    for (int i = 0; i < count; i++) {
                        inner->set(sym->value(), each->item(i));
                        result = EVAL(list->item(3), inner);
                    }
                    return result;
                }

                if (special == "if") {
                    checkArgsBetween("if", 2, 3, argCount);

                    bool isTrue = EVAL(list->item(1), env)->isTrue();
                    if (!isTrue && (argCount == 2)) {
                        return lcl::nilValue();
                    }
                    ast = list->item(isTrue ? 2 : 3);
                    continue; // TCO
                }

                if (special == "let*") {
                    checkArgsIs("let*", 2, argCount);
                    const lclSequence* bindings = VALUE_CAST(lclSequence, list->item(1));
                    int count = checkArgsEven("let*", bindings->count());
                    lclEnvPtr inner(new lclEnv(env));
                    for (int i = 0; i < count; i += 2) {
                        const lclSymbol* var = VALUE_CAST(lclSymbol, bindings->item(i));
                        inner->set(var->value(), EVAL(bindings->item(i + 1), inner));
                    }
                    ast = list->item(2);
                    env = inner;
                    continue; // TCO
                }

                if (special == "not") {
                    checkArgsIs("not", 1, argCount);
                    return EVAL(list->item(1), env)->isTrue() ? lcl::falseValue() : lcl::trueValue();
                }

                if (special == "or") {
                    checkArgsAtLeast("or", 2, argCount);
                    for (int i = 1; i <= argCount; i++) {
                        if (EVAL(list->item(i), env)->isTrue()) {
                            return lcl::trueValue(); // Short-Circuit
                        }
                    }
                    return lcl::falseValue();
                }

                if (special == "quasiquote") {
                    checkArgsIs("quasiquote", 1, argCount);
                    ast = quasiquote(list->item(1));
                    continue; // TCO
                }

                if (special == "quote") {
                    checkArgsIs("quote", 1, argCount);
                    return list->item(1);
                }

                if (special == "repeat") {
                    checkArgsAtLeast("repeat", 2, argCount);
                    const lclInteger* loop = VALUE_CAST(lclInteger, EVAL(list->item(1), env));
                    lclValuePtr result = lcl::nilValue();

                    for (int i = 0; i < loop->value(); i++) {
                        for (int j = 2; j <= argCount; j++) {
                            result = EVAL(list->item(j), env);
                        }
                    }
                    return result;
                }

                if (special == "set") {
                    checkArgsIs("set", 2, argCount);
                    // AutoLISP 'set' wertet das erste Argument zu einem Symbol aus
                    lclValuePtr target = EVAL(list->item(1), env);
                    const lclSymbol* id = VALUE_CAST(lclSymbol, target);
                    return env->set(id->value(), EVAL(list->item(2), env));
                }

                if (special == "setq") {
                    LCL_CHECK(checkArgsAtLeast(special.c_str(), 2, argCount) % 2 == 0, "setq: missing odd number");
                    lclValuePtr lastVal = lcl::nilValue();
                    for (int i = 1; i <= argCount; i += 2) {
                        const lclSymbol* id = VALUE_CAST(lclSymbol, list->item(i));
                        lastVal = env->set(id->value(), EVAL(list->item(i + 1), env));
                    }
                    return lastVal;
                }

                if (special == "trace") {
                    checkArgsIs("trace", 1, argCount);
                    String symUpper = strToUpper(list->item(1)->print(true));
                    shadowEnv->set(symUpper, lcl::trueValue());
                    return lcl::symbol(list->item(1)->print(true));
                }

                if (special == "untrace") {
                    checkArgsIs("untrace", 1, argCount);
                    String symUpper = strToUpper(list->item(1)->print(true));
                    shadowEnv->set(symUpper, lcl::nilValue());
                    return lcl::symbol(symUpper);
                }

                if (special == "try*") {
                    lclValuePtr tryBody = list->item(1);

                    if (argCount == 1) {
                        ast = tryBody;
                        continue; // TCO
                    }
                    checkArgsIs("try*", 2, argCount);
                    const lclList* catchBlock = VALUE_CAST(lclList, list->item(2));

                    checkArgsIs("catch*", 2, catchBlock->count() - 1);
                    LCL_CHECK(VALUE_CAST(lclSymbol,
                        catchBlock->item(0))->value() == "catch*",
                        "catch block must begin with catch*");

                    const lclSymbol* excSym = VALUE_CAST(lclSymbol, catchBlock->item(1));
                    lclValuePtr excVal;

                    try {
                        return EVAL(tryBody, env);
                    }
                    catch (String& s) {
                        excVal = lcl::string(s);
                    }
                    catch (lclEmptyInputException&) {
                        ast = lcl::nilValue();
                    }
                    catch (lclValuePtr& o) {
                        excVal = o;
                    }

                    if (excVal) {
                        env = lclEnvPtr(new lclEnv(env));
                        env->set(excSym->value(), excVal);
                        ast = catchBlock->item(2);
                    }
                    continue; // TCO
                }

                if (special == "while") {
                    checkArgsAtLeast("while", 2, argCount);
                    lclValuePtr result = lcl::nilValue();

                    while (EVAL(list->item(1), env)->isTrue()) {
                        for (int i = 2; i <= argCount; i++) {
                            result = EVAL(list->item(i), env);
                        }
                    }
                    return result;
                }
            }

            // Reguläre Funktions- oder Makro-Anwendung
            lclValuePtr op = EVAL(list->item(0), env);
            if (const lclLambda* lambda = DYNAMIC_CAST(lclLambda, op)) {
                if (lambda->isMacro()) {
                    ast = lambda->apply(list->begin() + 1, list->end());
                    traceDebug = false;
                    continue; // TCO
                }
                lclValueVec* items = STATIC_CAST(lclList, list->rest())->evalItems(env);
                ast = lambda->getBody();
                env = lambda->makeEnv(items->begin(), items->end());
                traceDebug = false;
                continue; // TCO
            }
            else {
                lclValueVec* items = STATIC_CAST(lclList, list->rest())->evalItems(env);
                return APPLY(op, items->begin(), items->end());
            }
        }
    }
    catch (int) {
        qDebug() << "[EVAL] exit by user";
        std::cerr << "[EVAL] exit by user" << std::endl;
        return lcl::nilValue();
    }
    catch (const char* e) {
        std::cerr << e << std::endl;
        return lcl::nilValue();
    }
}

String PRINT(lclValuePtr ast)
{
    return ast->print(true);
}

lclValuePtr APPLY(lclValuePtr op, lclValueIter argsBegin, lclValueIter argsEnd)
{
    const lclApplicable* handler = DYNAMIC_CAST(lclApplicable, op);
    LCL_CHECK(handler != NULL, "'%s' is not applicable", op->print(true).c_str());
    return handler->apply(argsBegin, argsEnd);
}

static bool isSymbol(lclValuePtr obj, const String& text)
{
    const lclSymbol* sym = DYNAMIC_CAST(lclSymbol, obj);
    return sym && (sym->value() == text);
}

static lclValuePtr starts_with(const lclValuePtr ast, const char* sym)
{
    const lclList* list = DYNAMIC_CAST(lclList, ast);
    if (!list || list->isEmpty() || !isSymbol(list->item(0), sym)) {
        return NULL;
    }
    checkArgsIs(sym, 1, list->count() - 1);
    return list->item(1);
}

static lclValuePtr quasiquote(lclValuePtr obj)
{
    if (DYNAMIC_CAST(lclSymbol, obj) || DYNAMIC_CAST(lclHash, obj)) {
        return lcl::list(lcl::symbol("quote"), obj);
    }

    const lclSequence* seq = DYNAMIC_CAST(lclSequence, obj);
    if (!seq) {
        return obj;
    }

    const lclValuePtr unquoted = starts_with(obj, "unquote");
    if (unquoted) {
        return unquoted;
    }

    lclValuePtr res = lcl::list(new lclValueVec(0));
    for (int i = seq->count() - 1; 0 <= i; i--) {
        const lclValuePtr elt = seq->item(i);
        const lclValuePtr spl_unq = starts_with(elt, "splice-unquote");
        if (spl_unq) {
            res = lcl::list(lcl::symbol("concat"), spl_unq, res);
        } else {
            res = lcl::list(lcl::symbol("cons"), quasiquote(elt), res);
        }
    }
    if (DYNAMIC_CAST(lclVector, obj)) {
        res = lcl::list(lcl::symbol("vec"), res);
    }
    return res;
}

static const char* lclFunctionTable[] = {
    "(defmacro! cond (fn* (& xs) (if (> (count xs) 0) (list 'if (first xs) (if (> (count xs) 1) (nth xs 1) (throw \"odd number of forms to cond\")) (cons 'cond (rest (rest xs)))))))",
    "(defmacro! 2+ (fn* (zahl)(+ zahl 2)))",
    "(def! load-file (fn* (filename) \
        (eval (read-string (str \"(do \" (slurp filename) \"\nnil)\")))))",
    "(defun *error* (msg) (princ \"error: \") (princ msg) (princ))",
    "(def! *host-language* \"C++\")",
    "(def! append concat)",
    "(def! length count)",
    "(def! load load-file)",
    "(def! strcat str)",
    "(def! type type?)",
    "(def! getangle getorient)",
    "(def! EOF -1)"
};

static void installFunctions(lclEnvPtr env)
{
    for (auto &function : lclFunctionTable) {
        rep(function, env);
    }
}

static void installEvalCore(lclEnvPtr env)
{
    for (auto &function : lclEvalFunctionTable) {
        env->set(function, lcl::builtin(true, function));
    }
}

// --- DCL GUI Helferfunktionen zur Vermeidung von Code-Duplikation ---

static void registerTileKeyAndAction(const lclGui* tile)
{
    if (!tile->value().key.empty()) {
        std::string envKey = std::to_string(tile->value().dialog_Id) + "_" + noQuotes(tile->value().key);
        if (!tile->value().action.empty()) {
            dclEnv->set(envKey, lcl::string(tile->value().action));
        } else {
            dclEnv->set(envKey, lcl::nilValue());
        }
    }
}

static void attachLayoutToParent(const lclGui* tile, QLayout* childLayout)
{
    int dlgId = tile->value().dialog_Id;
    if (!tile->value().has_parent) {
        for (auto& dlg : dclTiles) {
            if (dlg->value().dialog_Id == dlgId) {
                dlg->vlayout()->addLayout(childLayout);
                break;
            }
        }
    } else {
        for (int i = static_cast<int>(dclTiles.size()) - 2; i >= 0; i--) {
            if (LAYOUT_TILE & dclTiles[i]->value().id) {
                if (LAYOUT_ROW & dclTiles[i]->value().id) {
                    dclTiles[i]->hlayout()->addLayout(childLayout);
                } else {
                    dclTiles[i]->vlayout()->addLayout(childLayout);
                }
                break;
            }
        }
    }
}

static void attachWidgetToParent(const lclGui* tile, QWidget* childWidget)
{
    int dlgId = tile->value().dialog_Id;
    if (!tile->value().has_parent) {
        for (auto& dlg : dclTiles) {
            if (dlg->value().dialog_Id == dlgId) {
                dlg->vlayout()->addWidget(childWidget);
                break;
            }
        }
    } else {
        for (int i = static_cast<int>(dclTiles.size()) - 2; i >= 0; i--) {
            if (LAYOUT_TILE & dclTiles[i]->value().id) {
                if (LAYOUT_ROW & dclTiles[i]->value().id) {
                    dclTiles[i]->hlayout()->addWidget(childWidget);
                } else {
                    dclTiles[i]->vlayout()->addWidget(childWidget);
                }
                break;
            }
        }
    }
}

static void applyBoxAlignment(QLayout* hlayout, QLayout* vlayout, int alignment)
{
    switch (alignment) {
        case LEFT:       hlayout->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      hlayout->setAlignment(Qt::AlignRight); break;
        case TOP:        vlayout->setAlignment(Qt::AlignTop); break;
        case BOTTOM:     vlayout->setAlignment(Qt::AlignBottom); break;
        case CENTERED:   vlayout->setAlignment(Qt::AlignVCenter); hlayout->setAlignment(Qt::AlignHCenter); break;
        case HORIZONTAL: hlayout->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   vlayout->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }
}

static void applyFixedSize(QWidget* widget, double width, double height, double scale, int fallbackW, int fallbackH, const child_config_t& cfg)
{
    if (cfg.children_fixed_width) {
        widget->setMaximumWidth(int(width) ? int(width * scale) : fallbackW);
    }
    if (cfg.children_fixed_height) {
        widget->setMaximumHeight(int(height) ? int(height * scale) : fallbackH);
    }
}

static void bindMnemonicShortcut(const lclGui* tile, QWidget* targetWidget)
{
    String mnemonic = noQuotes(tile->value().mnemonic);
    if (mnemonic.empty()) {
        return;
    }
    int dlgId = tile->value().dialog_Id;
    for (auto& dlg : dclTiles) {
        if (dlg->value().dialog_Id == dlgId) {
            const lclDialog* d = static_cast<const lclDialog*>(dlg);
            QShortcut* shortcut = new QShortcut(QKeySequence(mnemonic.c_str()), d->dialog());
            QObject::connect(shortcut, &QShortcut::activated, targetWidget, [targetWidget]() {
                targetWidget->setFocus();
            });
            break;
        }
    }
}

void openTile(const lclGui* tile, const child_config_t child_cfg)
{
    qDebug() << "[openTile] start Name: " << tile->value().name.c_str();

    int dlgId = tile->value().dialog_Id;

    if (tile->value().id == DIALOG) {
        qDebug() << "[openTile] DIALOG init";
        dclEnv->set(std::to_string(dlgId) + "_dcl_result", lcl::integer(0));
        dclTiles.push_back(tile);
    } else {
        if (dclTiles.empty()) {
            return;
        }
        dclTiles.push_back(tile);

        switch (tile->value().id) {
            case EDIT_BOX: {
                const lclEdit* edit = static_cast<const lclEdit*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, edit->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:       edit->edit()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:      edit->edit()->setAlignment(Qt::AlignRight); break;
                        case TOP:        edit->edit()->setAlignment(Qt::AlignTop); break;
                        case BOTTOM:     edit->edit()->setAlignment(Qt::AlignBottom); break;
                        case CENTERED:   edit->edit()->setAlignment(Qt::AlignCenter); break;
                        case HORIZONTAL: edit->edit()->setAlignment(Qt::AlignHCenter); break;
                        case VERTICAL:   edit->edit()->setAlignment(Qt::AlignVCenter); break;
                        default: break;
                    }
                }
                applyFixedSize(edit->edit(), edit->value().width, edit->value().height, 1.0,
                               edit->edit()->width(), edit->edit()->height(), child_cfg);
                bindMnemonicShortcut(tile, edit->edit());
                break;
            }
            case LIST_BOX: {
                const lclListBox* list = static_cast<const lclListBox*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, list->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(list->hlayout(), list->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(list->list(), list->value().width, list->value().height, 10.0,
                               list->list()->width(), list->list()->height(), child_cfg);
                bindMnemonicShortcut(tile, list->list());
                break;
            }
            case ROW:
            case RADIO_ROW:
            case CONCATENATION: {
                const lclRow* r = static_cast<const lclRow*>(tile);
                attachWidgetToParent(tile, r->widget());
                break;
            }
            case BOXED_ROW:
            case BOXED_RADIO_ROW: {
                const lclBoxedRow* br = static_cast<const lclBoxedRow*>(tile);
                attachWidgetToParent(tile, br->groupbox());

                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:       br->groupbox()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:      br->groupbox()->setAlignment(Qt::AlignRight); break;
                        case TOP:        br->groupbox()->setAlignment(Qt::AlignTop); break;
                        case BOTTOM:     br->groupbox()->setAlignment(Qt::AlignBottom); break;
                        case CENTERED:   br->groupbox()->setAlignment(Qt::AlignCenter); break;
                        case HORIZONTAL: br->groupbox()->setAlignment(Qt::AlignHCenter); break;
                        case VERTICAL:   br->groupbox()->setAlignment(Qt::AlignVCenter); break;
                        default: break;
                    }
                }
                applyFixedSize(br->groupbox(), br->value().width, br->value().height, 1.0,
                               br->groupbox()->width(), br->groupbox()->height(), child_cfg);
                break;
            }
            case COLUMN:
            case PARAGRAPH:
            case RADIO_COLUMN: {
                const lclColumn* c = static_cast<const lclColumn*>(tile);
                attachWidgetToParent(tile, c->widget());
                break;
            }
            case BOXED_COLUMN:
            case BOXED_RADIO_COLUMN: {
                const lclBoxedColumn* bc = static_cast<const lclBoxedColumn*>(tile);
                attachWidgetToParent(tile, bc->groupbox());

                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:       bc->groupbox()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:      bc->groupbox()->setAlignment(Qt::AlignRight); break;
                        case TOP:        bc->groupbox()->setAlignment(Qt::AlignTop); break;
                        case BOTTOM:     bc->groupbox()->setAlignment(Qt::AlignBottom); break;
                        case CENTERED:   bc->groupbox()->setAlignment(Qt::AlignCenter); break;
                        case HORIZONTAL: bc->groupbox()->setAlignment(Qt::AlignHCenter); break;
                        case VERTICAL:   bc->groupbox()->setAlignment(Qt::AlignVCenter); break;
                        default: break;
                    }
                }
                applyFixedSize(bc->groupbox(), bc->value().width, bc->value().height, 1.0,
                               bc->groupbox()->width(), bc->groupbox()->height(), child_cfg);
                break;
            }
            case TEXT:
            case TEXT_PART:
            case ERRTILE: {
                const lclLabel* l = static_cast<const lclLabel*>(tile);
                attachWidgetToParent(tile, l->label());

                if (tile->value().id == ERRTILE) {
                    dclEnv->set(std::to_string(dlgId) + "_error", lcl::nilValue());
                }
                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:       l->label()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:      l->label()->setAlignment(Qt::AlignRight); break;
                        case TOP:
                            l->label()->setMinimumHeight(int(l->value().height * 1.5));
                            l->label()->setAlignment(Qt::AlignTop);
                            break;
                        case BOTTOM:
                            l->label()->setMinimumHeight(int(l->value().height * 1.5));
                            l->label()->setAlignment(Qt::AlignBottom);
                            break;
                        case CENTERED:   l->label()->setAlignment(Qt::AlignCenter); break;
                        case HORIZONTAL: l->label()->setAlignment(Qt::AlignHCenter); break;
                        case VERTICAL:   l->label()->setAlignment(Qt::AlignVCenter); break;
                        default: break;
                    }
                }
                applyFixedSize(l->label(), l->value().width, l->value().height, 1.0,
                               l->label()->width(), l->label()->height(), child_cfg);
                break;
            }
            case BUTTON: {
                const lclButton* b = static_cast<const lclButton*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, b->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(b->hlayout(), b->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(b->button(), b->value().width, b->value().height, 10.0, 80, 32, child_cfg);
                break;
            }
            case OK_ONLY: {
                const lclButton* b = static_cast<const lclButton*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_" + noQuotes(tile->value().key), lcl::nilValue());
                attachWidgetToParent(tile, b->button());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(b->hlayout(), b->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(b->button(), b->value().width, b->value().height, 10.0, 80, 32, child_cfg);
                break;
            }
            case POPUP_LIST: {
                const lclPopupList* lp = static_cast<const lclPopupList*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_" + noQuotes(tile->value().key), lcl::nilValue());
                attachLayoutToParent(tile, lp->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(lp->hlayout(), lp->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(lp->list(), lp->value().width, lp->value().height, 10.0,
                               lp->list()->width(), lp->list()->height(), child_cfg);
                bindMnemonicShortcut(tile, lp->list());
                break;
            }
            case RADIO_BUTTON: {
                const lclRadioButton* rb = static_cast<const lclRadioButton*>(tile);
                if (!tile->value().key.empty()) {
                    dclEnv->set(std::to_string(dlgId) + "_" + noQuotes(tile->value().key), lcl::nilValue());
                }
                attachLayoutToParent(tile, rb->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(rb->hlayout(), rb->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(rb->button(), rb->value().width, rb->value().height, 10.0, 80, 32, child_cfg);
                break;
            }
            case IMAGE: {
                const lclImage* img = static_cast<const lclImage*>(tile);
                attachWidgetToParent(tile, img->image());

                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:   img->image()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:  img->image()->setAlignment(Qt::AlignRight); break;
                        case TOP:
                            img->image()->setMinimumHeight(int(img->value().height * 1.5));
                            img->image()->setAlignment(Qt::AlignTop);
                            break;
                        case BOTTOM:
                            img->image()->setMinimumHeight(int(img->value().height * 1.5));
                            img->image()->setAlignment(Qt::AlignBottom);
                            break;
                        case CENTERED: img->image()->setAlignment(Qt::AlignCenter); break;
                        default: break;
                    }
                }
                applyFixedSize(img->image(), img->value().width, img->value().height, 1.0,
                               img->image()->width(), img->image()->height(), child_cfg);
                break;
            }
            case IMAGE_BUTTON: {
                const lclImageButton* b = static_cast<const lclImageButton*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, b->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(b->hlayout(), b->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(b->button(), b->value().width, b->value().height, 10.0, 80, 32, child_cfg);

                if (b->value().allow_accept && !b->value().is_default) {
                    for (auto& dlg : dclTiles) {
                        if (dlg->value().dialog_Id == dlgId) {
                            const lclDialog* d = static_cast<const lclDialog*>(dlg);
                            QShortcut* shortcut = new QShortcut(Qt::Key_Return | Qt::Key_Enter, d->dialog());
                            QObject::connect(shortcut, &QShortcut::activated, b->button(), [b]() {
                                b->button()->clicked(false);
                            });
                            break;
                        }
                    }
                }
                break;
            }
            case REGISTER: {
                const lclTabWidget* r = static_cast<const lclTabWidget*>(tile);
                if (tile->value().tiles) {
                    for (const auto& item : *tile->value().tiles) {
                        const lclGui* child = DYNAMIC_CAST(lclGui, item);
                        if (child && child->value().id == TAB) {
                            const lclWidget* tab = static_cast<const lclWidget*>(child);
                            dclTiles.push_back(child);
                            r->widget()->addTab(tab->widget(), noQuotes(child->value().label).c_str());
                            if (noQuotes(child->value().value) == "1") {
                                r->widget()->setCurrentWidget(tab->widget());
                            }
                            openTile(child);
                        }
                    }
                }
                for (auto& dlg : dclTiles) {
                    if (dlg->value().dialog_Id == dlgId) {
                        dlg->vlayout()->addWidget(r->widget());
                        break;
                    }
                }
                return;
            }
            case TAB:
                break;
            case SLIDER:
            case SCROLL:
            case DIAL: {
                const lclSlider* sl = static_cast<const lclSlider*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, sl->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(sl->hlayout(), sl->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(sl->slider(), sl->value().width, sl->value().height, 10.0,
                               sl->slider()->width(), sl->slider()->height(), child_cfg);
                bindMnemonicShortcut(tile, sl->slider());
                break;
            }
            case SPACER:
            case SPACER_0:
            case SPACER_1: {
                const lclSpacer* s = static_cast<const lclSpacer*>(tile);
                if (!s->value().has_parent) {
                    for (auto& dlg : dclTiles) {
                        if (dlg->value().dialog_Id == dlgId) {
                            dlg->vlayout()->addSpacerItem(s->spacer());
                            break;
                        }
                    }
                } else {
                    for (int i = static_cast<int>(dclTiles.size()) - 2; i >= 0; i--) {
                        if (LAYOUT_TILE & dclTiles[i]->value().id) {
                            if (LAYOUT_ROW & dclTiles[i]->value().id) {
                                dclTiles[i]->hlayout()->addSpacerItem(s->spacer());
                            } else {
                                dclTiles[i]->vlayout()->addSpacerItem(s->spacer());
                            }
                            break;
                        }
                    }
                }
                if (child_cfg.children_alignment != NOPOS) {
                    switch (child_cfg.children_alignment) {
                        case LEFT:       s->spacer()->setAlignment(Qt::AlignLeft); break;
                        case RIGHT:      s->spacer()->setAlignment(Qt::AlignRight); break;
                        case TOP:        s->spacer()->setAlignment(Qt::AlignTop); break;
                        case BOTTOM:     s->spacer()->setAlignment(Qt::AlignBottom); break;
                        case CENTERED:   s->spacer()->setAlignment(Qt::AlignCenter); break;
                        case HORIZONTAL: s->spacer()->setAlignment(Qt::AlignHCenter); break;
                        case VERTICAL:   s->spacer()->setAlignment(Qt::AlignVCenter); break;
                        default: break;
                    }
                }
                if (s->spacer()->widget()) {
                    applyFixedSize(s->spacer()->widget(), s->value().width, s->value().height, 10.0, 80, 32, child_cfg);
                }
                break;
            }
            case TOGGLE: {
                const lclToggle* tb = static_cast<const lclToggle*>(tile);
                registerTileKeyAndAction(tile);
                attachLayoutToParent(tile, tb->hlayout());

                if (child_cfg.children_alignment != NOPOS) {
                    applyBoxAlignment(tb->hlayout(), tb->vlayout(), child_cfg.children_alignment);
                }
                applyFixedSize(tb->toggle(), tb->value().width, tb->value().height, 10.0, 80, 32, child_cfg);
                break;
            }
            case OK_CANCEL: {
                const lclOkCancel* okc = static_cast<const lclOkCancel*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_accept", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_cancel", lcl::nilValue());
                attachLayoutToParent(tile, okc->hlayout());
                break;
            }
            case OK_CANCEL_HELP: {
                const lclOkCancelHelp* okch = static_cast<const lclOkCancelHelp*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_accept", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_cancel", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_help", lcl::nilValue());
                attachLayoutToParent(tile, okch->hlayout());
                break;
            }
            case OK_CANCEL_HELP_INFO: {
                const lclOkCancelHelpInfo* okchi = static_cast<const lclOkCancelHelpInfo*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_accept", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_cancel", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_help", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_info", lcl::nilValue());
                attachLayoutToParent(tile, okchi->hlayout());
                break;
            }
            case OK_CANCEL_HELP_ERRTILE: {
                const lclOkCancelHelpErrtile* okche = static_cast<const lclOkCancelHelpErrtile*>(tile);
                dclEnv->set(std::to_string(dlgId) + "_accept", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_cancel", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_help", lcl::nilValue());
                dclEnv->set(std::to_string(dlgId) + "_error", lcl::nilValue());
                attachLayoutToParent(tile, okche->vlayout());
                break;
            }
            default:
                break;
        }
    }

    child_config_t cfg = { false, false, NOPOS };
    if (tile->value().id & LAYOUT_PARENT_TILE) {
        cfg.children_fixed_height = tile->value().children_fixed_height;
        cfg.children_fixed_width = tile->value().children_fixed_width;
        cfg.children_alignment = tile->value().children_alignment;
    }

    if (tile->value().tiles) {
        for (const auto& item : *tile->value().tiles) {
            const lclGui* childTile = DYNAMIC_CAST(lclGui, item);
            if (childTile) {
                qDebug() << "[openTile] end: found: " << childTile->value().name.c_str();
                openTile(childTile, cfg);
            }
        }
    }
}

String strToUpper(String s)
{
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return std::toupper(c); });
    return s;
}

String noQuotes(const String& s)
{
    return s.size() >= 2 ? s.substr(1, s.size() - 2) : "";
}

static void checkForAlias(const String& com)
{
    if (com.size() < 3 ||
        std::toupper(static_cast<unsigned char>(com[0])) != 'C' ||
        com[1] != ':')
    {
        return;
    }

    String alias = com.substr(2);

    for (auto it = LclCom.begin(); it != LclCom.end();) {
        if (it->alias == alias) {
            it = LclCom.erase(it);
        } else {
            ++it;
        }
    }

    LclCom.push_back({ { alias }, { com } });
}

bool isAlias(const String& alias)
{
    for (const auto& entry : LclCom) {
        if (entry.alias == alias) {
            return true;
        }
    }
    return false;
}

#endif // DEVELOPER
