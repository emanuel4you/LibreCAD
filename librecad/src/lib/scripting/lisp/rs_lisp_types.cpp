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

#include "rs_lisp_debug.h"
#include "rs_lisp_env.h"
#include "rs_lisp_types.h"
#include "rs_lisp_main.h"
#include "rs_color.h"
#include "rs_dxfcolor.h"
#include "rs_settings.h"

#include "slide_draw_qpainter.h"

#include <cmath>
#include <iostream>
#include <algorithm>
#include <memory>
#include <typeinfo>
#include <regex>

#include <QObject>
#include <QApplication>
#include <QStyle>
#include <QAccessible>
#include <QFileInfo>

static const std::regex intRegex("^[-+]?\\d+$");

static inline void replaceValue(std::string &com, const std::string& value);
static inline void replaceReason(std::string &com, const std::string& reason);
static inline void replaceKey(std::string &com, const std::string& key);
static inline void replaceX(std::string &com, int x);
static inline void replaceY(std::string &com, int y);
static int getIcon(const char* label);

namespace lcl {
    lclValuePtr atom(lclValuePtr value) {
        return lclValuePtr(new lclAtom(value));
    }

    lclValuePtr boolean(bool value) {
        return value ? trueValue() : falseValue();
    }

    lclValuePtr type(LCLTYPE type) {
        switch (type) {
            case LCLTYPE::ATOM:         return typeAtom();
            case LCLTYPE::BUILTIN:      return typeBuiltin();
            case LCLTYPE::FILE:         return typeFile();
            case LCLTYPE::INT:          return typeInteger();
            case LCLTYPE::LIST:         return typeList();
            case LCLTYPE::MAP:          return typeMap();
            case LCLTYPE::REAL:         return typeReal();
            case LCLTYPE::STR:          return typeString();
            case LCLTYPE::SYM:          return typeSymbol();
            case LCLTYPE::VEC:          return typeVector();
            case LCLTYPE::KEYW:         return typeKeword();
            case LCLTYPE::ENAME:        return typeEname();
            case LCLTYPE::SELECTIONSET: return typeSelectionSet();
            default:                    return typeUndef();
        }
    }

    lclValuePtr builtin(const String& name, lclBuiltIn::ApplyFunc handler) {
        return lclValuePtr(new lclBuiltIn(name, handler));
    }

    lclValuePtr builtin(bool eval, const String& name) {
        return lclValuePtr(new lclBuiltIn(eval, name));
    }

    lclValuePtr ename(unsigned long int value) {
        return lclValuePtr(new lclEname(value));
    }

    lclValuePtr falseValue() {
        static lclValuePtr c(new lclConstant("false"));
        return c;
    }

    lclValuePtr file(const char *path, const char &mode) {
        return lclValuePtr(new lclFile(path, mode));
    }

    lclValuePtr hash(const lclHash::Map& map) {
        return lclValuePtr(new lclHash(map));
    }

    lclValuePtr hash(lclValueIter argsBegin, lclValueIter argsEnd, bool isEvaluated) {
        return lclValuePtr(new lclHash(argsBegin, argsEnd, isEvaluated));
    }

    lclValuePtr integer(int value) {
        return lclValuePtr(new lclInteger(value));
    }

    lclValuePtr integer(const String& token) {
        return integer(std::stoi(token));
    }

    lclValuePtr keyword(const String& token) {
        return lclValuePtr(new lclKeyword(token));
    }

    lclValuePtr lambda(const StringVec& bindings, lclValuePtr body, lclEnvPtr env) {
        return lclValuePtr(new lclLambda(bindings, body, env));
    }

    lclValuePtr list(lclValueVec* items) {
        return lclValuePtr(new lclList(items));
    }

    lclValuePtr list(lclValueIter begin, lclValueIter end) {
        return lclValuePtr(new lclList(begin, end));
    }

    lclValuePtr list(lclValuePtr a) {
        lclValueVec* items = new lclValueVec(1);
        (*items)[0] = a;
        return lclValuePtr(new lclList(items));
    }

    lclValuePtr list(lclValuePtr a, lclValuePtr b) {
        lclValueVec* items = new lclValueVec(2);
        (*items)[0] = a;
        (*items)[1] = b;
        return lclValuePtr(new lclList(items));
    }

    lclValuePtr list(lclValuePtr a, lclValuePtr b, lclValuePtr c) {
        lclValueVec* items = new lclValueVec(3);
        (*items)[0] = a;
        (*items)[1] = b;
        (*items)[2] = c;
        return lclValuePtr(new lclList(items));
    }

    lclValuePtr macro(const lclLambda& lambda) {
        return lclValuePtr(new lclLambda(lambda, true));
    }

    lclValuePtr nilValue() {
        static lclValuePtr c(new lclConstant("nil"));
        return c;
    }

    lclValuePtr nullValue() {
        static lclValuePtr c(new lclConstant(""));
        return c;
    }

    lclValuePtr ldouble(double value) {
        return lclValuePtr(new lclDouble(value));
    }

    lclValuePtr ldouble(const String& token) {
        return ldouble(std::stod(token));
    }

    lclValuePtr piValue() {
        static lclValuePtr c(new lclDouble(M_PI));
        return c;
    }

    lclValuePtr string(const String& token) {
        return lclValuePtr(new lclString(token));
    }

    lclValuePtr selectionset(unsigned int id) {
        return lclValuePtr(new lclSelectionSet(id));
    }

    lclValuePtr symbol(const String& token) {
        return lclValuePtr(new lclSymbol(token));
    }

    lclValuePtr trueValue() {
        static lclValuePtr c(new lclConstant("true"));
        return c;
    }

    lclValuePtr typeAtom()         { static lclValuePtr c(new lclConstant("ATOM")); return c; }
    lclValuePtr typeBuiltin()      { static lclValuePtr c(new lclConstant("SUBR")); return c; }
    lclValuePtr typeFile()         { static lclValuePtr c(new lclConstant("FILE")); return c; }
    lclValuePtr typeInteger()      { static lclValuePtr c(new lclConstant("INT")); return c; }
    lclValuePtr typeList()         { static lclValuePtr c(new lclConstant("LIST")); return c; }
    lclValuePtr typeMap()          { static lclValuePtr c(new lclConstant("MAP")); return c; }
    lclValuePtr typeReal()         { static lclValuePtr c(new lclConstant("REAL")); return c; }
    lclValuePtr typeSelectionSet() { static lclValuePtr c(new lclConstant("SELECTIONSET")); return c; }
    lclValuePtr typeString()       { static lclValuePtr c(new lclConstant("STR")); return c; }
    lclValuePtr typeSymbol()       { static lclValuePtr c(new lclConstant("SYM")); return c; }
    lclValuePtr typeUndef()        { static lclValuePtr c(new lclConstant("UNDEF")); return c; }
    lclValuePtr typeVector()       { static lclValuePtr c(new lclConstant("VEC")); return c; }
    lclValuePtr typeKeword()       { static lclValuePtr c(new lclConstant("KEYW")); return c; }
    lclValuePtr typeEname()        { static lclValuePtr c(new lclConstant("ENAME")); return c; }

    lclValuePtr vector(lclValueVec* items) {
        return lclValuePtr(new lclVector(items));
    }

    lclValuePtr vector(lclValueIter begin, lclValueIter end) {
        return lclValuePtr(new lclVector(begin, end));
    }

    lclValuePtr dclgui(const tile_t& tile)              { return lclValuePtr(new lclDclGui(tile)); }
    lclValuePtr dialog(const tile_t& tile)              { return lclValuePtr(new lclDialog(tile)); }
    lclValuePtr widget(const tile_t& tile)              { return lclValuePtr(new lclWidget(tile)); }
    lclValuePtr tabwidget(const tile_t& tile)           { return lclValuePtr(new lclTabWidget(tile)); }
    lclValuePtr boxedcolumn(const tile_t& tile)         { return lclValuePtr(new lclBoxedColumn(tile)); }
    lclValuePtr boxedrow(const tile_t& tile)            { return lclValuePtr(new lclBoxedRow(tile)); }
    lclValuePtr button(const tile_t& tile)              { return lclValuePtr(new lclButton(tile)); }
    lclValuePtr column(const tile_t& tile)              { return lclValuePtr(new lclColumn(tile)); }
    lclValuePtr image(const tile_t& tile)               { return lclValuePtr(new lclImage(tile)); }
    lclValuePtr imagebutton(const tile_t& tile)         { return lclValuePtr(new lclImageButton(tile)); }
    lclValuePtr label(const tile_t& tile)               { return lclValuePtr(new lclLabel(tile)); }
    lclValuePtr edit(const tile_t& tile)                { return lclValuePtr(new lclEdit(tile)); }
    lclValuePtr listbox(const tile_t& tile)             { return lclValuePtr(new lclListBox(tile)); }
    lclValuePtr okcancel(const tile_t& tile)            { return lclValuePtr(new lclOkCancel(tile)); }
    lclValuePtr okcancelhelp(const tile_t& tile)        { return lclValuePtr(new lclOkCancelHelp(tile)); }
    lclValuePtr okcancelhelpinfo(const tile_t& tile)    { return lclValuePtr(new lclOkCancelHelpInfo(tile)); }
    lclValuePtr okcancelhelperrtile(const tile_t& tile) { return lclValuePtr(new lclOkCancelHelpErrtile(tile)); }
    lclValuePtr popuplist(const tile_t& tile)           { return lclValuePtr(new lclPopupList(tile)); }
    lclValuePtr radiobutton(const tile_t& tile)         { return lclValuePtr(new lclRadioButton(tile)); }
    lclValuePtr row(const tile_t& tile)                 { return lclValuePtr(new lclRow(tile)); }
    lclValuePtr scroll(const tile_t& tile)              { return lclValuePtr(new lclScrollBar(tile)); }
    lclValuePtr slider(const tile_t& tile)              { return lclValuePtr(new lclSlider(tile)); }
    lclValuePtr dial(const tile_t& tile)                { return lclValuePtr(new lclDial(tile)); }
    lclValuePtr spacer(const tile_t& tile)              { return lclValuePtr(new lclSpacer(tile)); }
    lclValuePtr toggle(const tile_t& tile)              { return lclValuePtr(new lclToggle(tile)); }
}

lclValuePtr lclBuiltIn::apply(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    return m_handler(m_name, argsBegin, argsEnd);
}

static String makeHashKey(lclValuePtr key)
{
    if (const lclString* skey = DYNAMIC_CAST(lclString, key)) {
        return skey->print(true);
    }
    else if (const lclKeyword* kkey = DYNAMIC_CAST(lclKeyword, key)) {
        return kkey->print(true);
    }
    LCL_FAIL("'%s' is not a string or keyword", key->print(true).c_str());
    return "";
}

static lclHash::Map addToMap(lclHash::Map& map, lclValueIter argsBegin, lclValueIter argsEnd)
{
    for (auto it = argsBegin; it != argsEnd; ++it) {
        String key = makeHashKey(*it++);
        map[key] = *it;
    }
    return map;
}

static lclHash::Map createMap(lclValueIter argsBegin, lclValueIter argsEnd)
{
    LCL_CHECK(std::distance(argsBegin, argsEnd) % 2 == 0, "hash-map requires an even-sized list");
    lclHash::Map map;
    return addToMap(map, argsBegin, argsEnd);
}

lclHash::lclHash(lclValueIter argsBegin, lclValueIter argsEnd, bool isEvaluated)
    : m_map(createMap(argsBegin, argsEnd))
    , m_isEvaluated(isEvaluated)
{
}

lclHash::lclHash(const lclHash::Map& map)
    : m_map(map)
    , m_isEvaluated(true)
{
}

lclValuePtr lclHash::assoc(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    LCL_CHECK(std::distance(argsBegin, argsEnd) % 2 == 0, "assoc requires an even-sized list");
    lclHash::Map map(m_map);
    return lcl::hash(addToMap(map, argsBegin, argsEnd));
}

bool lclHash::contains(lclValuePtr key) const
{
    return m_map.find(makeHashKey(key)) != m_map.end();
}

lclValuePtr lclHash::dissoc(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    lclHash::Map map(m_map);
    for (auto it = argsBegin; it != argsEnd; ++it) {
        map.erase(makeHashKey(*it));
    }
    return lcl::hash(map);
}

lclValuePtr lclHash::eval(lclEnvPtr env)
{
    if (m_isEvaluated) {
        return lclValuePtr(this);
    }
    lclHash::Map map;
    for (const auto& pair : m_map) {
        map[pair.first] = EVAL(pair.second, env);
    }
    return lcl::hash(map);
}

lclValuePtr lclHash::get(lclValuePtr key) const
{
    auto it = m_map.find(makeHashKey(key));
    return it == m_map.end() ? lcl::nilValue() : it->second;
}

lclValuePtr lclHash::keys() const
{
    lclValueVec* keys = new lclValueVec();
    keys->reserve(m_map.size());
    for (const auto& pair : m_map) {
        if (!pair.first.empty() && pair.first[0] == '"') {
            keys->push_back(lcl::string(unescape(pair.first)));
        } else {
            keys->push_back(lcl::keyword(pair.first));
        }
    }
    return lcl::list(keys);
}

lclValuePtr lclHash::values() const
{
    lclValueVec* vals = new lclValueVec();
    vals->reserve(m_map.size());
    for (const auto& pair : m_map) {
        vals->push_back(pair.second);
    }
    return lcl::list(vals);
}

String lclHash::print(bool readably) const
{
    String s = "{";
    auto it = m_map.begin(), end = m_map.end();
    if (it != end) {
        s += it->first + " " + it->second->print(readably);
        ++it;
    }
    for (; it != end; ++it) {
        s += " " + it->first + " " + it->second->print(readably);
    }
    return s + "}";
}

bool lclHash::doIsEqualTo(const lclValue* rhs) const
{
    const lclHash::Map& r_map = static_cast<const lclHash*>(rhs)->m_map;
    if (m_map.size() != r_map.size()) {
        return false;
    }
    for (auto it0 = m_map.begin(), end0 = m_map.end(), it1 = r_map.begin();
         it0 != end0; ++it0, ++it1) {
        if (it0->first != it1->first || !it0->second->isEqualTo(it1->second.ptr())) {
            return false;
        }
    }
    return true;
}

lclLambda::lclLambda(const StringVec& bindings, lclValuePtr body, lclEnvPtr env)
    : m_bindings(bindings)
    , m_body(body)
    , m_env(env)
    , m_isMacro(false)
{
}

lclLambda::lclLambda(const lclLambda& that, lclValuePtr meta)
    : lclApplicable(meta)
    , m_bindings(that.m_bindings)
    , m_body(that.m_body)
    , m_env(that.m_env)
    , m_isMacro(that.m_isMacro)
{
}

lclLambda::lclLambda(const lclLambda& that, bool isMacro)
    : lclApplicable(that.m_meta)
    , m_bindings(that.m_bindings)
    , m_body(that.m_body)
    , m_env(that.m_env)
    , m_isMacro(isMacro)
{
}

lclValuePtr lclLambda::apply(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    return EVAL(m_body, makeEnv(argsBegin, argsEnd));
}

lclValuePtr lclLambda::doWithMeta(lclValuePtr meta) const
{
    return new lclLambda(*this, meta);
}

lclEnvPtr lclLambda::makeEnv(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    return lclEnvPtr(new lclEnv(m_env, m_bindings, argsBegin, argsEnd));
}

lclValuePtr lclList::conj(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    int oldItemCount = std::distance(begin(), end());
    int newItemCount = std::distance(argsBegin, argsEnd);

    lclValueVec* items = new lclValueVec(oldItemCount + newItemCount);
    std::reverse_copy(argsBegin, argsEnd, items->begin());
    std::copy(begin(), end(), items->begin() + newItemCount);

    return lcl::list(items);
}

lclValuePtr lclList::eval(lclEnvPtr env)
{
    if (count() == 0) {
        return lclValuePtr(this);
    }
    std::unique_ptr<lclValueVec> items(evalItems(env));
    auto it = items->begin();
    lclValuePtr op = *it;
    return APPLY(op, ++it, items->end());
}

String lclList::print(bool readably) const
{
    return '(' + lclSequence::print(readably) + ')';
}

lclValuePtr lclValue::eval(lclEnvPtr env)
{
    Q_UNUSED(env)
    return lclValuePtr(this);
}

bool lclValue::isEqualTo(const lclValue* rhs) const
{
    bool matchingTypes = (typeid(*this) == typeid(*rhs)) ||
        (dynamic_cast<const lclSequence*>(this) && dynamic_cast<const lclSequence*>(rhs)) ||
        (dynamic_cast<const lclInteger*>(this)  && dynamic_cast<const lclDouble*>(rhs))   ||
        (dynamic_cast<const lclDouble*>(this)   && dynamic_cast<const lclInteger*>(rhs));

    return matchingTypes && doIsEqualTo(rhs);
}

bool lclValue::isTrue() const
{
    return (this != lcl::falseValue().ptr()) && (this != lcl::nilValue().ptr());
}

lclValuePtr lclValue::meta() const
{
    return m_meta.ptr() == nullptr ? lcl::nilValue() : m_meta;
}

lclValuePtr lclValue::withMeta(lclValuePtr meta) const
{
    return doWithMeta(meta);
}

lclSequence::lclSequence(lclValueVec* items) : m_items(items) {}
lclSequence::lclSequence(lclValueIter begin, lclValueIter end) : m_items(new lclValueVec(begin, end)) {}
lclSequence::lclSequence(const lclSequence& that, lclValuePtr meta)
    : lclValue(meta), m_items(new lclValueVec(*(that.m_items))) {}
lclSequence::~lclSequence() { delete m_items; }

bool lclSequence::doIsEqualTo(const lclValue* rhs) const
{
    const lclSequence* rhsSeq = static_cast<const lclSequence*>(rhs);
    if (count() != rhsSeq->count()) {
        return false;
    }
    for (lclValueIter it0 = m_items->begin(), it1 = rhsSeq->begin(), end = m_items->end();
         it0 != end; ++it0, ++it1) {
        if (!(*it0)->isEqualTo((*it1).ptr())) {
            return false;
        }
    }
    return true;
}

lclValueVec* lclSequence::evalItems(lclEnvPtr env) const
{
    lclValueVec* items = new lclValueVec;
    items->reserve(count());
    for (const auto& item : *m_items) {
        items->push_back(EVAL(item, env));
    }
    return items;
}

lclValuePtr lclSequence::first() const
{
    return count() == 0 ? lcl::nilValue() : item(0);
}

String lclSequence::print(bool readably) const
{
    String str;
    auto end = m_items->cend();
    auto it = m_items->cbegin();
    if (it != end) {
        str += (*it)->print(readably);
        ++it;
    }
    for (; it != end; ++it) {
        str += " ";
        str += (*it)->print(readably);
    }
    return str;
}

bool lclSequence::isDotted() const
{
    return (count() == 3) && (m_items->at(1)->print(true) == ".");
}

lclValuePtr lclSequence::rest() const
{
    lclValueIter start = (count() > 0) ? begin() + 1 : end();
    return lcl::list(start, end());
}

lclValuePtr lclSequence::dotted() const
{
    return isDotted() ? item(2) : lcl::nilValue();
}

lclValuePtr lclSequence::reverse(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    lclValueVec* items = new lclValueVec(std::distance(argsBegin, argsEnd));
    std::reverse_copy(argsBegin, argsEnd, items->begin());
    return lcl::list(items);
}

lclValueVec* lclSequence::append(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    int oldItemCount = std::distance(begin(), end());
    int newItemCount = std::distance(argsBegin, argsEnd);

    lclValueVec* items = new lclValueVec(oldItemCount + newItemCount);
    std::copy(begin(), end(), items->begin());
    std::copy(argsBegin, argsEnd, items->begin() + oldItemCount);
    return items;
}

String lclString::escapedValue() const { return escape(value()); }
String lclString::print(bool readably) const { return readably ? escapedValue() : value(); }
lclValuePtr lclSymbol::eval(lclEnvPtr env) { return env->get(value()); }

lclValuePtr lclVector::conj(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    int oldItemCount = std::distance(begin(), end());
    int newItemCount = std::distance(argsBegin, argsEnd);

    lclValueVec* items = new lclValueVec(oldItemCount + newItemCount);
    std::copy(begin(), end(), items->begin());
    std::copy(argsBegin, argsEnd, items->begin() + oldItemCount);
    return lcl::vector(items);
}

lclValuePtr lclVector::eval(lclEnvPtr env) { return lcl::vector(evalItems(env)); }
String lclVector::print(bool readably) const { return '[' + lclSequence::print(readably) + ']'; }

bool lclInteger::doIsEqualTo(const lclValue* rhs) const
{
    if (const auto* rhsInt = dynamic_cast<const lclInteger*>(rhs)) {
        return m_value == rhsInt->m_value;
    }
    if (const auto* rhsDbl = dynamic_cast<const lclDouble*>(rhs)) {
        return double(m_value) == rhsDbl->value();
    }
    return false;
}

bool lclDouble::doIsEqualTo(const lclValue* rhs) const
{
    if (const auto* rhsDbl = dynamic_cast<const lclDouble*>(rhs)) {
        return m_value == rhsDbl->m_value;
    }
    if (const auto* rhsInt = dynamic_cast<const lclInteger*>(rhs)) {
        return m_value == double(rhsInt->value());
    }
    return false;
}

lclValuePtr lclFile::open()
{
    // Halte 'this' sofort in einem RefCountedPtr, damit bei Fehler kein Leak entsteht
    lclValuePtr self(this);
    switch (m_mode) {
        case 'w': m_value = fopen(m_path.c_str(), "w"); break;
        case 'r': m_value = fopen(m_path.c_str(), "r"); break;
        case 'a': m_value = fopen(m_path.c_str(), "a"); break;
        default:  return lcl::nilValue();
    }
    if (m_value == nullptr) {
        return lcl::nilValue();
    }
    return self;
}

lclValuePtr lclFile::close()
{
    LCL_CHECK(m_value != nullptr && fclose(m_value) == 0, "i/o can not close file");
    m_value = nullptr;
    return lcl::nilValue();
}

lclValuePtr lclFile::writeLine(const String &line)
{
    LCL_CHECK(m_value != nullptr && fprintf(m_value, "%s\n", line.c_str()) >= 0, "i/o can not write to file");
    return lcl::string(line);
}

lclValuePtr lclFile::writeChar(const char &c)
{
    LCL_CHECK(m_value != nullptr && fputc(c, m_value) != EOF, "i/o can not write to file");
    return lcl::integer(c);
}

lclValuePtr lclFile::readLine()
{
    if (!m_value) return lcl::nilValue();
    char buf[8192];
    if (fgets(buf, sizeof(buf), m_value)) {
        return lcl::string(buf);
    }
    return lcl::nilValue();
}

lclValuePtr lclFile::readChar()
{
    if (!m_value) return lcl::integer(-1);
    return lcl::integer(fgetc(m_value));
}

lclValuePtr lclGui::conj(lclValueIter argsBegin, lclValueIter argsEnd) const
{
    Q_UNUSED(argsBegin)
    Q_UNUSED(argsEnd)
    return lcl::dclgui(m_value);
}

// --- Gemeinsame DCL-Action-Ausführung ---
static inline void replaceAll(std::string& str, const std::string& from, const std::string& to);

static void triggerDclAction(const tile_t& tile, const std::string& keyOverride = "",
                             const std::string* valueStr = nullptr, const std::string* reasonStr = nullptr,
                             int x = -1, int y = -1)
{
    std::string key = keyOverride.empty() ? noQuotes(tile.key) : keyOverride;
    if (key.empty()) {
        return;
    }

    lclValuePtr val = dclEnv->get(std::to_string(tile.dialog_Id) + "_" + key);
    if (val->print(true) != "nil") {
        const lclString* str = VALUE_CAST(lclString, val);
        String action = "(do " + str->value() + ")";

        if (key == "accept" || QString::fromStdString(noQuotes(tile.label)).toUpper() == "OK") {
            dclEnv->set(std::to_string(tile.dialog_Id) + "_dcl_result", lcl::integer(1));
        }

        if (valueStr)  replaceValue(action, *valueStr);
        if (reasonStr) replaceReason(action, *reasonStr);
        if (x >= 0)    replaceX(action, x);
        if (y >= 0)    replaceY(action, y);
        replaceKey(action, key);

        lclValuePtr dataVal = dclEnv->get(std::to_string(tile.dialog_Id) + "_" + key + "_data");
        std::string dataStr = (dataVal && dataVal->print(true) != "nil") ? VALUE_CAST(lclString, dataVal)->value() : "";
        bool isPy = (action.find("(py-") != std::string::npos);
        replaceAll(action, "$data", isPy ? ("'" + dataStr + "'") : ("\"" + dataStr + "\""));

        LispRun_SimpleString(action.c_str());
    }
}

static void applyLayoutAlignment(QHBoxLayout* hlayout, QVBoxLayout* vlayout, pos_t alignment)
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

static void applyMnemonicToButton(QAbstractButton* btn, const tile_t& tile)
{
    String mnem = noQuotes(tile.mnemonic);
    if (mnem.size() == 1) {
        QString label = noQuotes(tile.label).c_str();
        QString mChar = mnem.c_str();
        if (!label.contains("&") && label.contains(mChar, Qt::CaseInsensitive)) {
            int idx = label.indexOf(mChar, 0, Qt::CaseInsensitive);
            label.insert(idx, '&');
            btn->setText(label);
        }
    }
}

lclDialog::lclDialog(const tile_t& tile)
    : lclGui(tile)
    , m_dialog(new QDialog)
    , m_layout(new QVBoxLayout(m_dialog))
{
    m_dialog->setWindowTitle(noQuotes(tile.label).empty()
        ? QObject::tr("LibreCAD [unnamed dialog]")
        : QString::fromStdString(noQuotes(tile.label)));

    m_dialog->setWindowFlags(Qt::Dialog | Qt::WindowTitleHint);
    m_dialog->setLayout(m_layout);
}

void lclDialog::addShortcut(const QString & key, QWidget *w)
{
    Q_UNUSED(key)
    Q_UNUSED(w)
}

lclWidget::lclWidget(const tile_t& tile)
    : lclGui(tile)
    , m_widget(new QWidget)
    , m_layout(new QVBoxLayout(m_widget))
{
    m_widget->setLayout(m_layout);
}

lclTabWidget::lclTabWidget(const tile_t& tile)
    : lclGui(tile)
    , m_widget(new QTabWidget)
{
}

lclButton::lclButton(const tile_t& tile)
    : lclGui(tile)
    , m_button(new QPushButton)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    m_button->setText(noQuotes(tile.label).c_str());
    m_button->setDefault(tile.is_default);

    int icon = getIcon(noQuotes(tile.label).c_str());
    if (icon != -1) {
        m_button->setIcon(m_button->style()->standardIcon(QStyle::StandardPixmap(icon)));
    }

    if (int(tile.width))  m_button->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_button->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_button->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : 80);
    }
    if (tile.fixed_height) {
        m_button->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : 32);
    }

    m_vlayout->addWidget(m_button);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_enabled)  m_button->setEnabled(false);
    if (!tile.is_tab_stop) m_button->setFocusPolicy(Qt::NoFocus);
    applyMnemonicToButton(m_button, tile);

    QObject::connect(m_button, &QPushButton::clicked, [this](bool checked) { clicked(checked); });
}

void lclButton::clicked(bool checked)
{
    Q_UNUSED(checked)
    triggerDclAction(this->value());
}

lclRadioButton::lclRadioButton(const tile_t& tile)
    : lclGui(tile)
    , m_button(new QRadioButton)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (tile.is_default) {
        m_button->setShortcut(Qt::Key_Return);
    }
    m_button->setText(noQuotes(tile.label).c_str());

    if (int(tile.width))  m_button->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_button->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_button->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : 80);
    }
    if (tile.fixed_height) {
        m_button->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : 32);
    }

    m_vlayout->addWidget(m_button);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_enabled)  m_button->setEnabled(false);
    if (!tile.is_tab_stop) m_button->setFocusPolicy(Qt::NoFocus);

    String val = noQuotes(tile.value);
    if (val == "1") m_button->setChecked(true);
    else if (val == "0") m_button->setChecked(false);

    applyMnemonicToButton(m_button, tile);

    QObject::connect(m_button, &QRadioButton::clicked, [this](bool checked) { clicked(checked); });
}

void lclRadioButton::clicked(bool checked)
{
    Q_UNUSED(checked)
    triggerDclAction(this->value());
}

lclRow::lclRow(const tile_t& tile)
    : lclGui(tile)
    , m_widget(new QWidget)
    , m_layout(new QHBoxLayout)
{
    m_widget->setLayout(m_layout);

    if (int(tile.width))  m_widget->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_widget->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_widget->setFixedWidth(int(tile.width) ? int(tile.width * 10) : m_widget->width());
    }
    if (tile.fixed_height) {
        m_widget->setFixedHeight(int(tile.height) ? int(tile.height * 10) : m_widget->height());
    }
    if (tile.id == CONCATENATION) {
        m_layout->setSpacing(0);
    }
}

lclBoxedColumn::lclBoxedColumn(const tile_t& tile)
    : lclGui(tile)
    , m_layout(new QVBoxLayout)
    , m_groupbox(new QGroupBox)
{
    m_groupbox->setTitle(noQuotes(tile.label).c_str());
    m_groupbox->setStyleSheet("QGroupBox { border: 1px solid silver; border-radius: 2px; margin-top: 5px; }"
                              " QGroupBox::title { subcontrol-origin: margin; left: 6px; padding: -8px 2px 0px 2px;}");
    m_groupbox->setLayout(m_layout);

    if (int(tile.width))  m_groupbox->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_groupbox->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_groupbox->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : m_groupbox->width());
    }
    if (tile.fixed_height) {
        m_groupbox->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : m_groupbox->height());
    }

    switch (tile.alignment) {
        case LEFT:       m_groupbox->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      m_groupbox->setAlignment(Qt::AlignRight); break;
        case TOP:        m_groupbox->setAlignment(Qt::AlignTop); break;
        case BOTTOM:     m_groupbox->setAlignment(Qt::AlignBottom); break;
        case CENTERED:   m_groupbox->setAlignment(Qt::AlignCenter); break;
        case HORIZONTAL: m_groupbox->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   m_groupbox->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }
}

lclBoxedRow::lclBoxedRow(const tile_t& tile)
    : lclGui(tile)
    , m_layout(new QHBoxLayout)
    , m_groupbox(new QGroupBox)
{
    m_groupbox->setTitle(noQuotes(tile.label).c_str());
    m_groupbox->setStyleSheet("QGroupBox { border: 1px solid silver; border-radius: 2px; margin-top: 5px; }"
                              " QGroupBox::title { subcontrol-origin: margin; left: 6px; padding: -8px 2px 0px 2px;}");
    m_groupbox->setLayout(m_layout);

    if (int(tile.width))  m_groupbox->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_groupbox->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_groupbox->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : m_groupbox->width());
    }
    if (tile.fixed_height) {
        m_groupbox->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : m_groupbox->height());
    }

    switch (tile.alignment) {
        case LEFT:       m_groupbox->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      m_groupbox->setAlignment(Qt::AlignRight); break;
        case TOP:        m_groupbox->setAlignment(Qt::AlignTop); break;
        case BOTTOM:     m_groupbox->setAlignment(Qt::AlignBottom); break;
        case CENTERED:   m_groupbox->setAlignment(Qt::AlignCenter); break;
        case HORIZONTAL: m_groupbox->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   m_groupbox->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }
}

lclColumn::lclColumn(const tile_t& tile)
    : lclGui(tile)
    , m_widget(new QWidget)
    , m_layout(new QVBoxLayout)
{
    m_widget->setLayout(m_layout);

    if (int(tile.width))  m_widget->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_widget->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_widget->setFixedWidth(int(tile.width) ? int(tile.width * 10) : m_widget->width());
    }
    if (tile.fixed_height) {
        m_widget->setFixedHeight(int(tile.height) ? int(tile.height * 10) : m_widget->height());
    }
    if (tile.id == PARAGRAPH) {
        m_layout->setSpacing(0);
    }
}

lclLabel::lclLabel(const tile_t& tile)
    : lclGui(tile)
    , m_label(new QLabel)
{
    m_label->setText(noQuotes(tile.label).c_str());

    QString style;
    if (tile.is_bold) {
        style += "font-weight: bold; ";
    }
    if (int(tile.height)) {
        m_label->setMinimumHeight(int(tile.height));
        style += QString("font-size: %1px;").arg(int(tile.height));
    }
    if (!style.isEmpty()) {
        m_label->setStyleSheet(style);
    }

    if (int(tile.width)) {
        m_label->setMinimumWidth(int(tile.width));
    }
    if (tile.fixed_width) {
        m_label->setMaximumWidth(int(tile.width) ? int(tile.width) : m_label->width());
    }
    if (tile.fixed_height) {
        m_label->setMaximumHeight(int(tile.height) ? int(tile.height) : m_label->height());
    }

    switch (tile.alignment) {
        case LEFT:       m_label->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      m_label->setAlignment(Qt::AlignRight); break;
        case TOP:
            m_label->setMinimumHeight(int(tile.height * 1.5));
            m_label->setAlignment(Qt::AlignTop);
            break;
        case BOTTOM:
            m_label->setMinimumHeight(int(tile.height * 1.5));
            m_label->setAlignment(Qt::AlignBottom);
            break;
        case CENTERED:   m_label->setAlignment(Qt::AlignCenter); break;
        case HORIZONTAL: m_label->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   m_label->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }
}

bool ListEvent::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::MouseButtonPress ||
        e->type() == QEvent::MouseButtonRelease ||
        e->type() == QEvent::KeyPress ||
        e->type() == QEvent::KeyRelease) {
        o->dumpObjectInfo();
    }
    return false;
}

lclPopupList::lclPopupList(const tile_t& tile)
    : lclGui(tile)
    , m_list(new QComboBox)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (int(tile.edit_width)) {
        m_list->setFixedWidth(m_list->fontMetrics().horizontalAdvance("0")
            * (int(tile.edit_width) + 1)
            + m_list->contentsMargins().left()
            + m_list->contentsMargins().right());
    }

    if (int(tile.width))  m_list->setMinimumWidth(int(tile.width));
    if (int(tile.height)) m_list->setMinimumHeight(int(tile.height));

    if (tile.fixed_width) {
        m_list->setMaximumWidth(int(tile.width) ? int(tile.width) : m_list->width());
    }
    if (tile.fixed_height) {
        m_list->setMaximumHeight(int(tile.height) ? int(tile.height) : m_list->height());
    }

    m_vlayout->addWidget(m_list);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_enabled)  m_list->setEnabled(false);
    if (!tile.is_tab_stop) m_list->setFocusPolicy(Qt::NoFocus);

    if (!noQuotes(tile.list).empty()) {
        QString listStr = noQuotes(tile.list).c_str();
        m_list->insertItems(0, listStr.split("\n"));
    }

    QObject::connect(m_list, &QComboBox::currentTextChanged, [this](const QString& text) {
        currentTextChanged(text);
    });
}

void lclPopupList::currentTextChanged(const QString &currentText)
{
    std::string val = currentText.toStdString();
    std::string reason = "1";
    triggerDclAction(this->value(), "", &val, &reason);
}

lclEdit::lclEdit(const tile_t& tile)
    : lclGui(tile)
    , m_edit(new QLineEdit)
    , m_label(new QLabel)
    , m_layout(new QHBoxLayout)
{
    m_edit->setText(noQuotes(tile.value).c_str());
    m_edit->setMaxLength(tile.edit_limit);

    if (int(tile.edit_width)) {
        m_edit->setFixedWidth(m_edit->fontMetrics().horizontalAdvance("0")
            * (int(tile.edit_width) + 1)
            + m_edit->contentsMargins().left()
            + m_edit->contentsMargins().right()
            + m_edit->textMargins().left()
            + m_edit->textMargins().right());
    }

    if (!noQuotes(tile.password_char).empty()) {
        m_edit->setEchoMode(QLineEdit::Password);
        DclEditStyle *style = new DclEditStyle(m_edit->style());
        style->setPasswordCharacter(noQuotes(tile.password_char).at(0));
        m_edit->setStyle(style);
    }

    if (int(tile.width))  m_edit->setMinimumWidth(int(tile.width));
    if (int(tile.height)) m_edit->setMinimumHeight(int(tile.height));

    if (tile.fixed_width) {
        m_edit->setMaximumWidth(int(tile.width) ? int(tile.width) : m_edit->width());
    }
    if (tile.fixed_height) {
        m_edit->setMaximumHeight(int(tile.height) ? int(tile.height) : m_edit->height());
    }

    switch (tile.alignment) {
        case LEFT:       m_edit->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      m_edit->setAlignment(Qt::AlignRight); break;
        case TOP:        m_edit->setAlignment(Qt::AlignTop); break;
        case BOTTOM:     m_edit->setAlignment(Qt::AlignBottom); break;
        case CENTERED:   m_edit->setAlignment(Qt::AlignCenter); break;
        case HORIZONTAL: m_edit->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   m_edit->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }

    if (!tile.is_tab_stop) m_edit->setFocusPolicy(Qt::NoFocus);

    if (!noQuotes(tile.label).empty()) {
        m_label->setText(noQuotes(tile.label).c_str());
        m_layout->addWidget(m_label);
    }
    m_layout->addWidget(m_edit);

    if (!tile.is_enabled) m_edit->setEnabled(false);

    QObject::connect(m_edit, &QLineEdit::textEdited, [this](const QString& text) {
        textEdited(text);
    });
}

void lclEdit::textEdited(const QString &text)
{
    std::string val = text.toStdString();
    std::string reason = "1";
    triggerDclAction(this->value(), "", &val, &reason);
}

lclListBox::lclListBox(const tile_t& tile)
    : lclGui(tile)
    , m_list(new QListWidget)
    , m_label(new QLabel)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (int(tile.edit_width)) {
        m_list->setFixedWidth(m_label->fontMetrics().horizontalAdvance("0")
            * (int(tile.edit_width) + 1)
            + m_list->contentsMargins().left()
            + m_list->contentsMargins().right()
            + m_label->margin());
    }

    if (int(tile.width))  m_list->setMinimumWidth(int(tile.width));
    if (int(tile.height)) m_list->setMinimumHeight(int(tile.height));

    if (tile.fixed_width) {
        m_list->setMaximumWidth(int(tile.width) ? int(tile.width) : m_list->width());
    }
    if (tile.fixed_height) {
        m_list->setMaximumHeight(int(tile.height) ? int(tile.height) : m_list->height());
    }

    if (!noQuotes(tile.label).empty()) {
        m_label->setText(noQuotes(tile.label).c_str());
        m_vlayout->addWidget(m_label);
    }

    m_vlayout->addWidget(m_list);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_tab_stop) m_list->setFocusPolicy(Qt::NoFocus);
    if (!tile.is_enabled)  m_list->setEnabled(false);
    if (tile.multiple_select) {
        m_list->setSelectionMode(QAbstractItemView::MultiSelection);
    }

    if (!noQuotes(tile.list).empty()) {
        QString listStr = noQuotes(tile.list).c_str();
        m_list->insertItems(0, listStr.split("\n"));
    }

    QObject::connect(m_list, &QListWidget::currentTextChanged, [this](const QString& text) {
        currentTextChanged(text);
    });
}

void lclListBox::currentTextChanged(const QString &currentText)
{
    std::string val = currentText.toStdString();
    std::string reason = "1";
    triggerDclAction(this->value(), "", &val, &reason);
}

template <typename SliderWidget>
static void initRangeWidget(SliderWidget* slider, QVBoxLayout* vlayout, QHBoxLayout* hlayout, const tile_t& tile)
{
    slider->setMinimum(int(tile.min_value));
    slider->setMaximum(int(tile.max_value));
    slider->setOrientation(tile.layout == VERTICAL ? Qt::Vertical : Qt::Horizontal);

    if (int(tile.width))  slider->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) slider->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        slider->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : slider->width());
    }
    if (tile.fixed_height) {
        slider->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : slider->height());
    }

    vlayout->addWidget(slider);
    hlayout->addLayout(vlayout);
    applyLayoutAlignment(hlayout, vlayout, tile.alignment);

    if (!tile.is_enabled)  slider->setEnabled(false);
    if (!tile.is_tab_stop) slider->setFocusPolicy(Qt::NoFocus);

    String valStr = noQuotes(tile.value);
    if (std::regex_match(valStr.c_str(), intRegex)) {
        slider->setValue(std::stoi(valStr));
    }
}

lclSlider::lclSlider(const tile_t& tile)
    : lclGui(tile)
    , m_slider(new QSlider)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (int(tile.small_increment)) m_slider->setSingleStep(int(tile.small_increment));
    if (int(tile.big_increment))   m_slider->setPageStep(int(tile.big_increment));

    initRangeWidget(m_slider, m_vlayout, m_hlayout, tile);

    QObject::connect(m_slider, &QSlider::valueChanged, [this](int value) { valueChanged(value); });
    QObject::connect(m_slider, &QSlider::sliderReleased, [this]() { sliderReleased(); });
}

void lclSlider::valueChanged(int value)
{
    std::string val = std::to_string(value);
    std::string reason = m_slider->tickInterval() ? "1" : "3";
    triggerDclAction(this->value(), "", &val, &reason);
}

void lclSlider::sliderReleased()
{
    std::string val = std::to_string(m_slider->value());
    std::string reason = "2";
    triggerDclAction(this->value(), "", &val, &reason);
}

lclScrollBar::lclScrollBar(const tile_t& tile)
    : lclGui(tile)
    , m_slider(new QScrollBar)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (int(tile.small_increment)) m_slider->setSingleStep(int(tile.small_increment));
    if (int(tile.big_increment))   m_slider->setPageStep(int(tile.big_increment));

    initRangeWidget(m_slider, m_vlayout, m_hlayout, tile);

    QObject::connect(m_slider, &QScrollBar::valueChanged, [this](int value) { valueChanged(value); });
    QObject::connect(m_slider, &QScrollBar::sliderReleased, [this]() { sliderReleased(); });
}

void lclScrollBar::valueChanged(int value)
{
    std::string val = std::to_string(value);
    std::string reason = "1";
    triggerDclAction(this->value(), "", &val, &reason);
}

void lclScrollBar::sliderReleased()
{
    std::string val = std::to_string(m_slider->value());
    std::string reason = "2";
    triggerDclAction(this->value(), "", &val, &reason);
}

lclDial::lclDial(const tile_t& tile)
    : lclGui(tile)
    , m_slider(new QDial)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    initRangeWidget(m_slider, m_vlayout, m_hlayout, tile);

    QObject::connect(m_slider, &QDial::valueChanged, [this](int value) { valueChanged(value); });
    QObject::connect(m_slider, &QDial::sliderReleased, [this]() { sliderReleased(); });
}

void lclDial::valueChanged(int value)
{
    std::string val = std::to_string(value);
    std::string reason = "1";
    triggerDclAction(this->value(), "", &val, &reason);
}

void lclDial::sliderReleased()
{
    std::string val = std::to_string(m_slider->value());
    std::string reason = "2";
    triggerDclAction(this->value(), "", &val, &reason);
}

lclSpacer::lclSpacer(const tile_t& tile)
    : lclGui(tile)
    , m_spacer(new QSpacerItem(int(tile.width * 10), int(tile.height * 10),
                               tile.fixed_width ? QSizePolicy::Fixed : QSizePolicy::Minimum,
                               tile.fixed_height ? QSizePolicy::Fixed : QSizePolicy::Minimum))
{
    switch (tile.alignment) {
        case LEFT:       m_spacer->setAlignment(Qt::AlignLeft); break;
        case RIGHT:      m_spacer->setAlignment(Qt::AlignRight); break;
        case TOP:        m_spacer->setAlignment(Qt::AlignTop); break;
        case BOTTOM:     m_spacer->setAlignment(Qt::AlignBottom); break;
        case CENTERED:   m_spacer->setAlignment(Qt::AlignCenter); break;
        case HORIZONTAL: m_spacer->setAlignment(Qt::AlignHCenter); break;
        case VERTICAL:   m_spacer->setAlignment(Qt::AlignVCenter); break;
        default: break;
    }
}

lclToggle::lclToggle(const tile_t& tile)
    : lclGui(tile)
    , m_toggle(new QCheckBox)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    m_toggle->setText(noQuotes(tile.label).c_str());

    if (tile.is_default) {
        m_toggle->setShortcut(Qt::Key_Return);
    }

    if (int(tile.width))  m_toggle->setMinimumWidth(int(tile.width * 10));
    if (int(tile.height)) m_toggle->setMinimumHeight(int(tile.height * 10));

    if (tile.fixed_width) {
        m_toggle->setMaximumWidth(int(tile.width) ? int(tile.width * 10) : 80);
    }
    if (tile.fixed_height) {
        m_toggle->setMaximumHeight(int(tile.height) ? int(tile.height * 10) : 32);
    }

    m_vlayout->addWidget(m_toggle);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_enabled)  m_toggle->setEnabled(false);
    if (!tile.is_tab_stop) m_toggle->setFocusPolicy(Qt::NoFocus);
    if (noQuotes(tile.value) == "1") m_toggle->setChecked(true);

    applyMnemonicToButton(m_toggle, tile);

    QObject::connect(m_toggle, &QCheckBox::stateChanged, [this](int state) { stateChanged(state); });
}

void lclToggle::stateChanged(int state)
{
    std::string val = (state > 0) ? "1" : "0";
    triggerDclAction(this->value(), "", &val);
}

lclImageButton::lclImageButton(const tile_t& tile)
    : lclGui(tile)
    , m_button(new QDclButton)
    , m_vlayout(new QVBoxLayout)
    , m_hlayout(new QHBoxLayout)
{
    if (tile.is_default) {
        m_button->setShortcut(Qt::Key_Return);
    }

    if (int(tile.width))  m_button->setMinimumWidth(int(tile.width));
    if (int(tile.height)) m_button->setMinimumHeight(int(tile.height));

    if (tile.fixed_width) {
        m_button->setMaximumWidth(int(tile.width) ? int(tile.width) : 82);
    }
    if (tile.fixed_height) {
        m_button->setMaximumHeight(int(tile.height) ? int(tile.height) : m_button->height());
    }

    m_vlayout->addWidget(m_button);
    m_hlayout->addLayout(m_vlayout);
    applyLayoutAlignment(m_hlayout, m_vlayout, tile.alignment);

    if (!tile.is_enabled)  m_button->setEnabled(false);
    if (!tile.is_tab_stop) m_button->setFocusPolicy(Qt::NoFocus);

    m_button->setAutoFillBackground(true);
    QPalette p = m_button->palette();
    p.setColor(QPalette::Window, getDclQColor(tile.color));
    m_button->setPalette(p);

    QObject::connect(m_button, &QDclButton::clicked, [this](bool checked) { clicked(checked); });
}

void lclImageButton::clicked(bool checked)
{
    Q_UNUSED(checked)
    triggerDclAction(this->value(), "", nullptr, nullptr, m_button->width(), m_button->height());
}

lclImage::lclImage(const tile_t& tile)
    : lclGui(tile)
    , m_image(new QDclLabel)
{
    if (int(tile.width))  m_image->setMinimumWidth(int(tile.width));
    if (int(tile.height)) m_image->setMinimumHeight(int(tile.height));

    if (tile.fixed_width) {
        m_image->setMaximumWidth(int(tile.width) ? int(tile.width) : m_image->width());
    }
    if (tile.fixed_height) {
        m_image->setMaximumHeight(int(tile.height) ? int(tile.height) : m_image->height());
    }

    switch (tile.alignment) {
        case LEFT:     m_image->setAlignment(Qt::AlignLeft); break;
        case RIGHT:    m_image->setAlignment(Qt::AlignRight); break;
        case TOP:
            m_image->setMinimumHeight(int(value().height * 1.5));
            m_image->setAlignment(Qt::AlignTop);
            break;
        case BOTTOM:
            m_image->setMinimumHeight(int(value().height * 1.5));
            m_image->setAlignment(Qt::AlignBottom);
            break;
        case CENTERED: m_image->setAlignment(Qt::AlignCenter); break;
        default: break;
    }

    if (!tile.is_enabled)  m_image->setEnabled(false);
    if (!tile.is_tab_stop) m_image->setFocusPolicy(Qt::NoFocus);

    m_image->setAutoFillBackground(true);
    QPalette p = m_image->palette();
    p.setColor(QPalette::Window, getDclQColor(tile.color));
    m_image->setPalette(p);
}

static void setupStandardButton(QPushButton* btn, const QString& text, QStyle::StandardPixmap iconId, bool isDefault = false)
{
    btn->setText(text);
    btn->setDefault(isDefault);
    btn->setIcon(btn->style()->standardIcon(iconId));
    btn->setFixedWidth(80);
}

lclOkCancel::lclOkCancel(const tile_t& tile)
    : lclGui(tile)
    , m_btnOk(new QPushButton)
    , m_btnCancel(new QPushButton)
    , m_layout(new QHBoxLayout)
{
    setupStandardButton(m_btnOk, QObject::tr("&OK"), QStyle::SP_DialogOkButton, true);
    setupStandardButton(m_btnCancel, QObject::tr("&Cancel"), QStyle::SP_DialogCancelButton);

    m_layout->addWidget(m_btnOk);
    m_layout->addWidget(m_btnCancel);
    m_layout->setAlignment(Qt::AlignLeft);

    QObject::connect(m_btnOk, &QPushButton::clicked, [this](bool c) { okClicked(c); });
    QObject::connect(m_btnCancel, &QPushButton::clicked, [this](bool c) { cancelClicked(c); });
}

void lclOkCancel::okClicked(bool)     { triggerDclAction(this->value(), "accept"); }
void lclOkCancel::cancelClicked(bool) { triggerDclAction(this->value(), "cancel"); }

lclOkCancelHelp::lclOkCancelHelp(const tile_t& tile)
    : lclGui(tile)
    , m_btnOk(new QPushButton)
    , m_btnCancel(new QPushButton)
    , m_btnHelp(new QPushButton)
    , m_layout(new QHBoxLayout)
{
    setupStandardButton(m_btnOk, QObject::tr("&OK"), QStyle::SP_DialogOkButton, tile.is_default);
    setupStandardButton(m_btnCancel, QObject::tr("&Cancel"), QStyle::SP_DialogCancelButton);
    setupStandardButton(m_btnHelp, QObject::tr("&Help"), QStyle::SP_DialogHelpButton);

    m_layout->addWidget(m_btnOk);
    m_layout->addWidget(m_btnCancel);
    m_layout->addWidget(m_btnHelp);
    m_layout->setAlignment(Qt::AlignLeft);

    QObject::connect(m_btnOk, &QPushButton::clicked, [this](bool c) { okClicked(c); });
    QObject::connect(m_btnCancel, &QPushButton::clicked, [this](bool c) { cancelClicked(c); });
    QObject::connect(m_btnHelp, &QPushButton::clicked, [this](bool c) { helpClicked(c); });
}

void lclOkCancelHelp::okClicked(bool)     { triggerDclAction(this->value(), "accept"); }
void lclOkCancelHelp::cancelClicked(bool) { triggerDclAction(this->value(), "cancel"); }
void lclOkCancelHelp::helpClicked(bool)   { triggerDclAction(this->value(), "help"); }

lclOkCancelHelpInfo::lclOkCancelHelpInfo(const tile_t& tile)
    : lclGui(tile)
    , m_btnOk(new QPushButton)
    , m_btnCancel(new QPushButton)
    , m_btnHelp(new QPushButton)
    , m_btnInfo(new QPushButton)
    , m_layout(new QHBoxLayout)
{
    setupStandardButton(m_btnOk, QObject::tr("&OK"), QStyle::SP_DialogOkButton, tile.is_default);
    setupStandardButton(m_btnCancel, QObject::tr("&Cancel"), QStyle::SP_DialogCancelButton);
    setupStandardButton(m_btnHelp, QObject::tr("&Help"), QStyle::SP_DialogHelpButton);
    setupStandardButton(m_btnInfo, QObject::tr("&Info"), QStyle::SP_FileDialogInfoView);

    m_layout->addWidget(m_btnOk);
    m_layout->addWidget(m_btnCancel);
    m_layout->addWidget(m_btnHelp);
    m_layout->addWidget(m_btnInfo);
    m_layout->setAlignment(Qt::AlignLeft);

    QObject::connect(m_btnOk, &QPushButton::clicked, [this](bool c) { okClicked(c); });
    QObject::connect(m_btnCancel, &QPushButton::clicked, [this](bool c) { cancelClicked(c); });
    QObject::connect(m_btnHelp, &QPushButton::clicked, [this](bool c) { helpClicked(c); });
    QObject::connect(m_btnInfo, &QPushButton::clicked, [this](bool c) { infoClicked(c); });
}

void lclOkCancelHelpInfo::okClicked(bool)     { triggerDclAction(this->value(), "accept"); }
void lclOkCancelHelpInfo::cancelClicked(bool) { triggerDclAction(this->value(), "cancel"); }
void lclOkCancelHelpInfo::helpClicked(bool)   { triggerDclAction(this->value(), "help"); }
void lclOkCancelHelpInfo::infoClicked(bool)   { triggerDclAction(this->value(), "info"); }

lclOkCancelHelpErrtile::lclOkCancelHelpErrtile(const tile_t& tile)
    : lclGui(tile)
    , m_btnOk(new QPushButton)
    , m_btnCancel(new QPushButton)
    , m_btnHelp(new QPushButton)
    , m_errTile(new QLabel)
    , m_hlayout(new QHBoxLayout)
    , m_layout(new QVBoxLayout)
{
    setupStandardButton(m_btnOk, QObject::tr("&OK"), QStyle::SP_DialogOkButton, tile.is_default);
    setupStandardButton(m_btnCancel, QObject::tr("&Cancel"), QStyle::SP_DialogCancelButton);
    setupStandardButton(m_btnHelp, QObject::tr("&Help"), QStyle::SP_DialogHelpButton);

    m_hlayout->addWidget(m_btnOk);
    m_hlayout->addWidget(m_btnCancel);
    m_hlayout->addWidget(m_btnHelp);

    m_layout->addLayout(m_hlayout);
    m_layout->addWidget(m_errTile);
    m_layout->setAlignment(Qt::AlignLeft);

    QObject::connect(m_btnOk, &QPushButton::clicked, [this](bool c) { okClicked(c); });
    QObject::connect(m_btnCancel, &QPushButton::clicked, [this](bool c) { cancelClicked(c); });
    QObject::connect(m_btnHelp, &QPushButton::clicked, [this](bool c) { helpClicked(c); });
}

void lclOkCancelHelpErrtile::okClicked(bool)     { triggerDclAction(this->value(), "accept"); }
void lclOkCancelHelpErrtile::cancelClicked(bool) { triggerDclAction(this->value(), "cancel"); }
void lclOkCancelHelpErrtile::helpClicked(bool)   { triggerDclAction(this->value(), "help"); }

// --- Gemeinsame Zeichenlogik für QDclLabel und QDclButton ---
static void paintDclVectors(QPainter& painter, const dclVectors& pixs)
{
    for (const auto& l : pixs) {
        if (l.action == DCL_LINE) {
            painter.setPen(QPen(getDclQColor(static_cast<color_t>(l.color))));
            painter.drawLine(l.x1, l.y1, l.x2, l.y2);
        }
        else if (l.action == DCL_RECT) {
            painter.fillRect(l.x1, l.y1, l.x2, l.y2, QBrush(getDclQColor(static_cast<color_t>(l.color)), Qt::SolidPattern));
        }
        else if (l.action == DCL_TXT) {
            QRect boundingRect;
            QFont font = painter.font();
            font.setPixelSize(l.y2);
            painter.setFont(font);
            painter.setPen(QPen(getDclQColor(static_cast<color_t>(l.color))));
            painter.drawText(l.x1, l.y1, l.x2, l.y2, (Qt::AlignLeft | Qt::AlignTop), l.str, &boundingRect);
        }
        else if (l.action == DCL_PIX) {
            if (QFile::exists(l.str)) {
                painter.drawImage(QRect(l.x1, l.y1, l.x2, l.y2), QImage(l.str));
            } else {
                qDebug() << "[paintDclVectors] image file not found:" << l.str;
            }
        }
        else if (l.action == DCL_SLD) {
            QString file = l.str;
            if (file.contains("(") && file.contains(")")) {
                QStringList name = file.split("(");
                if (name.size() == 2) {
                    QFileInfo slideFileInfo(name.at(0));
                    if (slideFileInfo.suffix().toLower() != "slb") {
                        file = name.at(0) + ".slb(" + name.at(1);
                    }
                }
            } else {
                QFileInfo slideFileInfo(file);
                if (slideFileInfo.suffix().toLower() != "sld") {
                    file += ".sld";
                }
            }

            const QStringList path = file.split("(");
            if (!path.isEmpty() && QFile::exists(path.at(0))) {
                auto bgc = QColor(LC_GET_STR("background", RS_Settings::BACKGROUND));
                bool darkBackground = ((bgc.red() * 299 + bgc.green() * 587 + bgc.blue() * 114) / 1000 < 125);

                slide_draw_qpainter(&painter, l.x1, l.y1, l.x2, l.y2 * l.color / 1000,
                                    darkBackground, qUtf8Printable(file));
            } else {
                qDebug() << "[paintDclVectors] slide file not found:" << file;
            }
        }
    }
}

QDclLabel::QDclLabel(QWidget *parent)
    : QLabel(parent), m_pixs(new dclVectors) {}

void QDclLabel::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    paintDclVectors(painter, *m_pixs);
    QLabel::paintEvent(event);
}

void QDclLabel::addLine(int x1, int y1, int x2, int y2, int color) { m_pixs->push_back({ x1, y1, x2, y2, color, "", DCL_LINE }); }
void QDclLabel::addRect(int x1, int y1, int w, int h, int color)   { m_pixs->push_back({ x1, y1, w, h, color, "", DCL_RECT }); }
void QDclLabel::addText(int x1, int y1, int w, int h, const QString &text, int color) { m_pixs->push_back({ x1, y1, w, h, color, text, DCL_TXT }); }
void QDclLabel::addPicture(int x1, int y1, int w, int h, double ar, const QString &name) { m_pixs->push_back({ x1, y1, w, h, int(ar * 1000), name, DCL_PIX }); }
void QDclLabel::addSlide(int x1, int y1, int w, int h, double ar, const QString &name)   { m_pixs->push_back({ x1, y1, w, h, int(ar * 1000), name, DCL_SLD }); }

QDclButton::QDclButton(QWidget *parent)
    : QAbstractButton(parent), m_pixs(new dclVectors) {}

void QDclButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    paintDclVectors(painter, *m_pixs);
}

void QDclButton::addLine(int x1, int y1, int x2, int y2, int color) { m_pixs->push_back({ x1, y1, x2, y2, color, "", DCL_LINE }); }
void QDclButton::addRect(int x1, int y1, int w, int h, int color)   { m_pixs->push_back({ x1, y1, w, h, color, "", DCL_RECT }); }
void QDclButton::addText(int x1, int y1, int w, int h, const QString &text, int color) { m_pixs->push_back({ x1, y1, w, h, color, text, DCL_TXT }); }
void QDclButton::addPicture(int x1, int y1, int w, int h, double ar, const QString &name) { m_pixs->push_back({ x1, y1, w, h, int(ar * 100), name, DCL_PIX }); }
void QDclButton::addSlide(int x1, int y1, int w, int h, double ar, const QString &name)   { m_pixs->push_back({ x1, y1, w, h, int(ar * 100), name, DCL_SLD }); }

static inline void replaceAll(std::string& str, const std::string& from, const std::string& to)
{
    size_t pos = 0;
    while ((pos = str.find(from, pos)) != std::string::npos) {
        str.replace(pos, from.length(), to);
        pos += to.length();
    }
}

static inline void replaceValue(std::string &com, const std::string& value)
{
    bool isPy = (com.find("(py-") != std::string::npos);
    replaceAll(com, "$value", isPy ? ("'" + value + "'") : ("\"" + value + "\""));
}

static inline void replaceReason(std::string &com, const std::string& reason)
{
    replaceAll(com, "$reason", reason);
}

static inline void replaceKey(std::string &com, const std::string& key)
{
    bool isPy = (com.find("(py-") != std::string::npos);
    replaceAll(com, "$key", isPy ? ("'" + key + "'") : ("\"" + key + "\""));
}

static inline void replaceX(std::string &com, int x) { replaceAll(com, "$x", std::to_string(x)); }
static inline void replaceY(std::string &com, int y) { replaceAll(com, "$y", std::to_string(y)); }

QColor getDclQColor(int c)
{
    if (c >= 0 && c < 257) {
        return RS_DXFColor::toQColor(c);
    }
    if (c == -1000) return QApplication::palette().color(QPalette::WindowText);
    if (c == -1001) return QApplication::palette().color(QPalette::Window);
    if (c == -1002) return QApplication::palette().color(QPalette::Base);
    return Qt::black;
}

static int getIcon(const char* label)
{
    QString str = QString(label).toLower().remove('&').remove(' ');
    for (int i = 0; i < MAX_DCL_ICONS; i++) {
        if (str == dclIcon[i].name) {
            return dclIcon[i].id;
        }
    }
    return -1;
}

attribute_id_t getDclAttributeId(const String& str)
{
    for (int i = 0; i < MAX_DCL_ATTR; i++) {
        if (str == dclAttribute[i].name) {
            return dclAttribute[i].id;
        }
    }
    return NOATTR;
}

#endif // DEVELOPER
