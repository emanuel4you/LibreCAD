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
#include "rs_lisp.h"

#include "rs_lisp_lcl.h"
#include "rs_lisp_env.h"
#include "rs_lisp_staticlist.h"
#include "rs_lisp_types.h"
#include "rs_lisp_main.h"

#include "lc_defaults.h"

#include "rs_scriptingapi.h"
#include "rs.h"
#include "rs_scripting_inputhandle.h"
#include "rs_eventhandler.h"
#include "rs_filterdxfrw.h"
#include "rs_graphicview.h"
#include "rs_entity.h"
#include "rs_arc.h"
#include "rs_block.h"
#include "rs_circle.h"
#include "rs_ellipse.h"
#include "rs_line.h"
#include "rs_hatch.h"
#include "rs_image.h"
#include "rs_insert.h"
#include "rs_mtext.h"
#include "rs_point.h"
#include "rs_polyline.h"
#include "rs_settings.h"
#include "rs_text.h"
#include "rs_solid.h"
#include "rs_layer.h"
#include "rs_fontlist.h"
#include "qg_actionhandler.h"

#ifndef _WIN32
#include <termios.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#endif

#include <stdio.h>
#include <math.h>
#include <cstdlib>
#include <cctype>
#include <climits>
#include <chrono>
#include <ctime>
#include <cmath>
#include <fstream>
#include <iostream>
#include <filesystem>
#include <random>

/* temp defined */
#include <regex>
#include "lc_linetypenames.h"
#include "lc_colornumbers.h"

unsigned int tmpFileCount = 0;

typedef std::regex Regex;
static const Regex intRegex("[+-]?[0-9]+|[+-]?0[xX][0-9A-Fa-f]");
static const Regex floatRegex("[+-]?[0-9]+(?:\\.[0-9]+)?(?:[eE][+-]?[0-9]+)?");
static const Regex floatPointRegex("[.]{1}\\d+$");

static lclValuePtr entget(lclEname *en, const std::vector<QString>& appFilter = {});
static lclValuePtr entget(lclEname *en, const std::vector<QString>& appFilter)
{
    RS_ScriptingApiData d;
    if (!en || !RS_SCRIPTINGAPI->entget(en->value(), d, appFilter)) {
        return lcl::nilValue();
    }

    lclValueVec* entity = new lclValueVec();
    lclValuePtr entityList = lcl::list(entity);

    auto addDotted = [&](int code, lclValuePtr val) {
        lclValueVec* pair = new lclValueVec(3);
        (*pair)[0] = lcl::integer(code);
        (*pair)[1] = lcl::symbol(".");
        (*pair)[2] = val;
        entity->push_back(lcl::list(pair));
    };

    auto addPoint = [&](int code, const RS_Vector& v, bool is2D = false) {
        lclValueVec* pt = new lclValueVec(is2D ? 3 : 4);
        (*pt)[0] = lcl::integer(code);
        (*pt)[1] = lcl::ldouble(v.x);
        (*pt)[2] = lcl::ldouble(v.y);
        if (!is2D) {
            (*pt)[3] = lcl::ldouble(v.z);
        }
        entity->push_back(lcl::list(pt));
    };

    addDotted(-1, lcl::ename(en->value()));
    addDotted(0, lcl::string(d.etype.toStdString()));
    if (d.parentId > 0) {
        addDotted(330, lcl::ename(d.parentId));
    }
    addDotted(5, lcl::string(d.handle.toStdString()));

    if (!d.linetype.isEmpty()) {
        addDotted(6, lcl::string(d.linetype.toStdString()));
    }
    if (!d.gc_lineWidth.empty()) {
        addDotted(48, lcl::ldouble(d.dxfWidth));
    }
    if (!d.gc_62.empty()) {
        addDotted(62, lcl::integer(d.gc_62.front()));
        if (d.exactRgb >= 0) {
            addDotted(420, lcl::integer(d.exactRgb));
        }
    }

    if (!d.gc_100.empty()) {
        addDotted(100, lcl::string(d.gc_100[0].toStdString()));
    }
    addDotted(67, lcl::integer(0));
    addDotted(410, lcl::string("Model"));
    addDotted(8, lcl::string(d.layer.toStdString()));

    if (d.gc_100.size() > 1) {
        addDotted(100, lcl::string(d.gc_100[1].toStdString()));
    }

    if (d.etype == "LWPOLYLINE") {
        for (size_t i = 0; i < d.gc_10.size(); ++i) {
            addPoint(10, d.gc_10[i], true);
            addDotted(40, lcl::ldouble(i < d.gc_40.size() ? d.gc_40[i] : 0.0));
            addDotted(41, lcl::ldouble(i < d.gc_41.size() ? d.gc_41[i] : 0.0));
            addDotted(42, lcl::ldouble(i < d.gc_42.size() ? d.gc_42[i] : 0.0));
        }
        if (!d.gc_70.empty()) addDotted(70, lcl::integer(d.gc_70.front()));
    }
    else if (d.etype == "SPLINE") {
        if (!d.gc_70.empty()) addDotted(70, lcl::integer(d.gc_70.front()));
        if (!d.gc_71.empty()) addDotted(71, lcl::integer(d.gc_71.front()));
        if (!d.gc_72.empty()) addDotted(72, lcl::integer(d.gc_72.front()));
        if (!d.gc_73.empty()) addDotted(73, lcl::integer(d.gc_73.front()));
        if (!d.gc_74.empty()) addDotted(74, lcl::integer(d.gc_74.front()));
        if (!d.gc_42.empty()) addDotted(42, lcl::ldouble(d.gc_42.front()));
        if (!d.gc_43.empty()) addDotted(43, lcl::ldouble(d.gc_43.front()));
        if (!d.gc_44.empty()) addDotted(44, lcl::ldouble(d.gc_44.front()));
        for (const auto& cp : d.gc_10) addPoint(10, cp);
        for (const auto& fp : d.gc_11) addPoint(11, fp);
        for (double k : d.gc_40) addDotted(40, lcl::ldouble(k));
    }
    else if (d.etype == "IMAGE") {
        if (!d.gc_10.empty()) addPoint(10, d.gc_10.front());
        if (!d.gc_11.empty()) addPoint(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPoint(12, d.gc_12.front());
        if (!d.gc_13.empty()) addPoint(13, d.gc_13.front(), true);
        addDotted(340, lcl::string(d.text.toStdString()));
        if (!d.gc_70.empty())  addDotted(70, lcl::integer(d.gc_70.front()));
        if (!d.gc_280.empty()) addDotted(280, lcl::integer(d.gc_280.front()));
        if (!d.gc_281.empty()) addDotted(281, lcl::integer(d.gc_281.front()));
        if (!d.gc_282.empty()) addDotted(282, lcl::integer(d.gc_282.front()));
        if (!d.gc_283.empty()) addDotted(283, lcl::integer(d.gc_283.front()));
        if (!d.gc_71.empty())  addDotted(71, lcl::integer(d.gc_71.front()));
        for (const auto& c : d.gc_14) addPoint(14, c);
    }
    else {
        if (!d.block.isEmpty()) addDotted(2, lcl::string(d.block.toStdString()));
        if (!d.style.isEmpty()) addDotted(d.etype == "DIMENSION" ? 3 : 7, lcl::string(d.style.toStdString()));
        if (!d.text.isEmpty())  addDotted(1, lcl::string(d.text.toStdString()));

        for (const auto& v : d.gc_10) addPoint(10, v);
        for (const auto& v : d.gc_11) addPoint(11, v);
        for (const auto& v : d.gc_12) addPoint(12, v);
        for (const auto& v : d.gc_13) addPoint(13, v);
        for (const auto& v : d.gc_14) addPoint(14, v);
        for (const auto& v : d.gc_15) addPoint(15, v);
        for (const auto& v : d.gc_16) addPoint(16, v);

        for (double v : d.gc_40) addDotted(40, lcl::ldouble(v));
        for (double v : d.gc_41) addDotted(41, lcl::ldouble(v));
        for (double v : d.gc_42) addDotted(42, lcl::ldouble(v));
        for (double v : d.gc_43) addDotted(43, lcl::ldouble(v));
        for (double v : d.gc_44) addDotted(44, lcl::ldouble(v));
        for (double v : d.gc_45) addDotted(45, lcl::ldouble(v));

        for (double v : d.gc_50) addDotted(50, lcl::ldouble(v));
        for (double v : d.gc_51) addDotted(51, lcl::ldouble(v));
        for (double v : d.gc_52) addDotted(52, lcl::ldouble(v));

        for (int v : d.gc_70) addDotted(70, lcl::integer(v));
        for (int v : d.gc_71) addDotted(71, lcl::integer(v));
        for (int v : d.gc_72) addDotted(72, lcl::integer(v));
        for (int v : d.gc_73) addDotted(73, lcl::integer(v));
        for (int v : d.gc_91) addDotted(91, lcl::integer(v));
        for (int v : d.gc_92) addDotted(92, lcl::integer(v));
        for (int v : d.gc_93) addDotted(93, lcl::integer(v));

        if (d.gc_100.size() > 2) {
            addDotted(100, lcl::string(d.gc_100[2].toStdString()));
        }
    }

    if (d.etype != "DIMENSION") {
        addPoint(210, RS_Vector(0.0, 0.0, 1.0));
    }

    if (!d.xdata.empty()) {
        lclValueVec* xdataRoot = new lclValueVec();
        xdataRoot->push_back(lcl::integer(-3));

        lclValueVec* currentAppList = nullptr;
        for (const auto& var : d.xdata) {
            if (!var) continue;
            if (var->code() == 1001 && var->type() == DRW_Variant::STRING && var->content.s) {
                if (currentAppList) {
                    xdataRoot->push_back(lcl::list(currentAppList));
                }
                currentAppList = new lclValueVec();
                currentAppList->push_back(lcl::string(*var->content.s));
                continue;
            }
            if (!currentAppList) continue;

            if (var->type() == DRW_Variant::STRING && var->content.s) {
                lclValueVec* pair = new lclValueVec(3);
                (*pair)[0] = lcl::integer(var->code());
                (*pair)[1] = lcl::symbol(".");
                (*pair)[2] = lcl::string(*var->content.s);
                currentAppList->push_back(lcl::list(pair));
            } else if (var->type() == DRW_Variant::INTEGER) {
                lclValueVec* pair = new lclValueVec(3);
                (*pair)[0] = lcl::integer(var->code());
                (*pair)[1] = lcl::symbol(".");
                (*pair)[2] = lcl::integer(var->content.i);
                currentAppList->push_back(lcl::list(pair));
            } else if (var->type() == DRW_Variant::INTEGER64) {
                lclValueVec* pair = new lclValueVec(3);
                (*pair)[0] = lcl::integer(var->code());
                (*pair)[1] = lcl::symbol(".");
                (*pair)[2] = lcl::integer(static_cast<int>(var->content.i64));
                currentAppList->push_back(lcl::list(pair));
            } else if (var->type() == DRW_Variant::DOUBLE) {
                lclValueVec* pair = new lclValueVec(3);
                (*pair)[0] = lcl::integer(var->code());
                (*pair)[1] = lcl::symbol(".");
                (*pair)[2] = lcl::ldouble(var->content.d);
                currentAppList->push_back(lcl::list(pair));
            } else if (var->type() == DRW_Variant::COORD && var->content.v) {
                lclValueVec* pt = new lclValueVec(4);
                (*pt)[0] = lcl::integer(var->code());
                (*pt)[1] = lcl::ldouble(var->content.v->x);
                (*pt)[2] = lcl::ldouble(var->content.v->y);
                (*pt)[3] = lcl::ldouble(var->content.v->z);
                currentAppList->push_back(lcl::list(pt));
            }
        }
        if (currentAppList) {
            xdataRoot->push_back(lcl::list(currentAppList));
        }
        if (xdataRoot->size() > 1) {
            entity->push_back(lcl::list(xdataRoot));
        } else {
            delete xdataRoot;
        }
    }

    return entityList;
}

static lclValuePtr getvar(const String& var)
{
    int int_result = 0;
    double v1_result = 0.0;
    double v2_result = 0.0;
    double v3_result = 0.0;
    std::string str_result;

    RS_ScriptingApi::SysVarResult res = RS_SCRIPTINGAPI->getvar(var.c_str(), int_result, v1_result, v2_result, v3_result, str_result);
    switch (res) {
        case RS_ScriptingApi::Int:      return lcl::integer(int_result);
        case RS_ScriptingApi::Double:   return lcl::ldouble(v1_result);
        case RS_ScriptingApi::String:   return lcl::string(str_result);
        case RS_ScriptingApi::Vector2D: return lcl::list(lcl::ldouble(v1_result), lcl::ldouble(v2_result));
        case RS_ScriptingApi::Vector3D: return lcl::list(lcl::ldouble(v1_result), lcl::ldouble(v2_result), lcl::ldouble(v3_result));
        default:                        return lcl::nilValue();
    }
}

bool getApiData(lclValueVec* items, RS_ScriptingApiData &apiData);

#define CHECK_ARGS_IS(expected) \
    checkArgsIs(name.c_str(), expected, \
                  std::distance(argsBegin, argsEnd))

#define CHECK_ARGS_BETWEEN(min, max) \
    checkArgsBetween(name.c_str(), min, max, \
                       std::distance(argsBegin, argsEnd))

#define CHECK_ARGS_AT_LEAST(expected) \
    checkArgsAtLeast(name.c_str(), expected, \
                        std::distance(argsBegin, argsEnd))

#define FLOAT_PTR \
    (argsBegin->ptr()->type() == LCLTYPE::REAL)

#define INT_PTR \
    (argsBegin->ptr()->type() == LCLTYPE::INT)

#define STR_PTR \
    (argsBegin->ptr()->type() == LCLTYPE::STR)

#define LIST_PTR \
    (argsBegin->ptr()->type() == LCLTYPE::LIST)

#define NIL_PTR \
    (argsBegin->ptr()->print(true) == "nil")

#define TRUE_PTR \
    (argsBegin->ptr()->print(true) == "true")

#define T_PTR \
    (argsBegin->ptr()->print(true) == "T")

#define FALSE_PTR \
    (argsBegin->ptr()->print(true) == "false")

bool argsHasFloat(lclValueIter argsBegin, lclValueIter argsEnd)
{
    for (auto it = argsBegin; it != argsEnd; ++it) {
        if (it->ptr()->type() == LCLTYPE::REAL) {
            return true;
        }
    }
    return false;
}

#define ARGS_HAS_FLOAT \
    argsHasFloat(argsBegin, argsEnd)

#define AG_INT(name) \
    CHECK_IS_NUMBER(argsBegin->ptr()) \
    lclInteger* name = VALUE_CAST(lclInteger, *argsBegin++)

#define ADD_INT_VAL(val) \
    CHECK_IS_NUMBER(argsBegin->ptr()) \
    lclInteger val = dynamic_cast<lclInteger*>(argsBegin->ptr());

#define ADD_FLOAT_VAL(val) \
    CHECK_IS_NUMBER(argsBegin->ptr()) \
    lclDouble val = dynamic_cast<lclDouble*>(argsBegin->ptr());

#define ADD_LIST_VAL(val) \
    lclList val = dynamic_cast<lclList*>(argsBegin->ptr());

#define SET_INT_VAL(opr, checkDivByZero) \
    ADD_INT_VAL(*intVal) \
    intValue = intValue opr intVal->value(); \
    if (checkDivByZero) { \
        LCL_CHECK(intVal->value() != 0, "Division by zero"); }

#define SET_FLOAT_VAL(opr, checkDivByZero) \
    if (FLOAT_PTR) \
    { \
        ADD_FLOAT_VAL(*floatVal) \
        floatValue = floatValue opr floatVal->value(); \
        if (checkDivByZero) { \
            LCL_CHECK(floatVal->value() != 0.0, "Division by zero"); } \
    } \
    else \
    { \
        ADD_INT_VAL(*intVal) \
        floatValue = floatValue opr double(intVal->value()); \
        if (checkDivByZero) { \
            LCL_CHECK(intVal->value() != 0, "Division by zero"); } \
    }

static String printValues(lclValueIter begin, lclValueIter end,
                           const String& sep, bool readably);

static int countValues(lclValueIter begin, lclValueIter end);

static StaticList<lclBuiltIn*> handlers;

#define ARG(type, name) type* name = VALUE_CAST(type, *argsBegin++)

#define FUNCNAME(uniq) builtIn ## uniq
#define HRECNAME(uniq) handler ## uniq
#define BUILTIN_DEF(uniq, symbol) \
    static lclBuiltIn::ApplyFunc FUNCNAME(uniq); \
    static StaticList<lclBuiltIn*>::Node HRECNAME(uniq) \
        (handlers, new lclBuiltIn(symbol, FUNCNAME(uniq))); \
    lclValuePtr FUNCNAME(uniq)(const String& name, \
        lclValueIter argsBegin, lclValueIter argsEnd)

#define BUILTIN(symbol)  BUILTIN_DEF(__LINE__, symbol)

#define BUILIN_ALIAS(uniq) \
    FUNCNAME(uniq)(name, argsBegin, argsEnd)

#define BUILTIN_ISA(symbol, type) \
    BUILTIN(symbol) { \
        CHECK_ARGS_IS(1); \
        return lcl::boolean(DYNAMIC_CAST(type, *argsBegin)); \
    }

#define BUILTIN_IS(op, constant) \
    BUILTIN(op) { \
        CHECK_ARGS_IS(1); \
        return lcl::boolean(*argsBegin == lcl::constant()); \
    }

#define BUILTIN_INTOP(op, checkDivByZero) \
    BUILTIN(#op) { \
        BUILTIN_VAL(op, checkDivByZero); \
        }

#define BUILTIN_VAL(opr, checkDivByZero) \
    int args = CHECK_ARGS_AT_LEAST(0); \
    if (args == 0) { \
        return lcl::integer(0); \
    } \
    if (args == 1) { \
        if (FLOAT_PTR) { \
            ADD_FLOAT_VAL(*floatValue) \
            return lcl::ldouble(floatValue->value()); \
        } else { \
            ADD_INT_VAL(*intValue) \
            return lcl::integer(intValue->value()); \
        } \
    } \
    if (ARGS_HAS_FLOAT) { \
        BUILTIN_FLOAT_VAL(opr, checkDivByZero) \
    } else { \
        BUILTIN_INT_VAL(opr, checkDivByZero) \
    }

#define BUILTIN_FLOAT_VAL(opr, checkDivByZero) \
    [[maybe_unused]] double floatValue = 0; \
    SET_FLOAT_VAL(+, false); \
    argsBegin++; \
    do { \
        SET_FLOAT_VAL(opr, checkDivByZero); \
        argsBegin++; \
    } while (argsBegin != argsEnd); \
    return lcl::ldouble(floatValue);

#define BUILTIN_INT_VAL(opr, checkDivByZero) \
    [[maybe_unused]] int intValue = 0; \
    SET_INT_VAL(+, false); \
    argsBegin++; \
    do { \
        SET_INT_VAL(opr, checkDivByZero); \
        argsBegin++; \
    } while (argsBegin != argsEnd); \
    return lcl::integer(intValue);

#define BUILTIN_FUNCTION(foo) \
    CHECK_ARGS_IS(1); \
    if (FLOAT_PTR) { \
        ADD_FLOAT_VAL(*lhs) \
        return lcl::ldouble(foo(lhs->value())); } \
    else { \
        ADD_INT_VAL(*lhs) \
        return lcl::ldouble(foo(lhs->value())); }

#define BUILTIN_OP_COMPARE(opr) \
    CHECK_ARGS_IS(2); \
    if (((argsBegin->ptr()->type() == LCLTYPE::LIST) && ((argsBegin + 1)->ptr()->type() == LCLTYPE::LIST)) || \
        ((argsBegin->ptr()->type() == LCLTYPE::VEC) && ((argsBegin + 1)->ptr()->type() == LCLTYPE::VEC))) { \
        ARG(lclSequence, lhs); \
        ARG(lclSequence, rhs); \
        return lcl::boolean(lhs->count() opr rhs->count()); } \
    if (ARGS_HAS_FLOAT) { \
        if (FLOAT_PTR) { \
            ADD_FLOAT_VAL(*floatLhs) \
            argsBegin++; \
            if (FLOAT_PTR) { \
                ADD_FLOAT_VAL(*floatRhs) \
                return lcl::boolean(floatLhs->value() opr floatRhs->value()); } \
            else { \
               ADD_INT_VAL(*intRhs) \
               return lcl::boolean(floatLhs->value() opr double(intRhs->value())); } } \
        else { \
            ADD_INT_VAL(*intLhs) \
            argsBegin++; \
            ADD_FLOAT_VAL(*floatRhs) \
            return lcl::boolean(double(intLhs->value()) opr floatRhs->value()); } } \
    else { \
        ADD_INT_VAL(*intLhs) \
        argsBegin++; \
        ADD_INT_VAL(*intRhs) \
        return lcl::boolean(intLhs->value() opr intRhs->value()); }

// helper foo to cast integer (64 bit) type to char (8 bit) type
unsigned char itoa64(const int &sign)
{
    int bit64[8];
    unsigned char result = 0;

    if(sign < 0)
    {
        std::cout << "Warning: out of char value!" << std::endl;
        return result;
    }

    for (int i = 0; i < 8; i++)
    {
        bit64[i] = (sign >> i) & 1;
        if (bit64[i])
        {
            result |= 1 << i;
        }
    }
    return result;
}

bool compareNat(const String& a, const String& b)
{
    //std::cout << a << " " << b << std::endl;
    if (a.empty()) {
        return true;
    }
    if (b.empty()) {
        return false;
    }
    if (std::isdigit(a[0], std::locale()) && !std::isdigit(b[0], std::locale())) {
        return false;
    }
    if (!std::isdigit(a[0], std::locale()) && std::isdigit(b[0], std::locale())) {
        return false;
    }
    if (!std::isdigit(a[0], std::locale()) && !std::isdigit(b[0], std::locale())) {
        //std::cout << "HIT no dig" << std::endl;
        if (a[0] == '.' &&
            b[0] == '.' &&
            a.size() > 1 &&
            b.size() > 1) {
            return (std::toupper(a[1], std::locale()) < std::toupper(b[1], std::locale()));
        }

        if (std::toupper(a[0], std::locale()) == std::toupper(b[0], std::locale())) {
            return compareNat(a.substr(1), b.substr(1));
        }
        return (std::toupper(a[0], std::locale()) < std::toupper(b[0], std::locale()));
    }

    // Both strings begin with digit --> parse both numbers
    std::istringstream issa(a);
    std::istringstream issb(b);
    int ia, ib;
    issa >> ia;
    issb >> ib;
    if (ia != ib)
        return ia < ib;

    // Numbers are the same --> remove numbers and recurse
    String anew, bnew;
    std::getline(issa, anew);
    std::getline(issb, bnew);
    return (compareNat(anew, bnew));
}

bool compareNatPath(const std::filesystem::path& a, const std::filesystem::path& b)
{
    return compareNat(a.string(), b.string());
}

template <typename TP>
std::time_t to_time_t(TP tp)
{
    using namespace std::chrono;
    auto sctp = time_point_cast<system_clock::duration>(tp - TP::clock::now()
              + system_clock::now());
    return system_clock::to_time_t(sctp);
}

BUILTIN_ISA("atom?",        lclAtom);
BUILTIN_ISA("double?",      lclDouble);
BUILTIN_ISA("file?",        lclFile);
BUILTIN_ISA("integer?",     lclInteger);
BUILTIN_ISA("keyword?",     lclKeyword);
BUILTIN_ISA("list?",        lclList);
BUILTIN_ISA("map?",         lclHash);
BUILTIN_ISA("sequential?",  lclSequence);
BUILTIN_ISA("string?",      lclString);
BUILTIN_ISA("symbol?",      lclSymbol);
BUILTIN_ISA("vector?",      lclVector);

BUILTIN_INTOP(+,            false);
BUILTIN_INTOP(/,            true);
BUILTIN_INTOP(*,            false);

BUILTIN_IS("true?",         trueValue);
BUILTIN_IS("false?",        falseValue);
BUILTIN_IS("nil?",          nilValue);

BUILTIN("-")
{
    int args = CHECK_ARGS_AT_LEAST(0);

    if (args == 0)
    {
        return lcl::integer(0);
    }

    if (args == 1)
    {
        if (FLOAT_PTR)
        {
            ADD_FLOAT_VAL(*lhs)
            return lcl::ldouble(-lhs->value());
        }
        else
        {
            ADD_INT_VAL(*lhs)
            return lcl::integer(-lhs->value());
        }
    }

    if (ARGS_HAS_FLOAT)
    {
        BUILTIN_FLOAT_VAL(-, false);
    }
    else
    {
        BUILTIN_INT_VAL(-, false);
    }
}

BUILTIN("%")
{
    CHECK_ARGS_AT_LEAST(2);
    if (ARGS_HAS_FLOAT) {
        return lcl::nilValue();
    } else {
        BUILTIN_INT_VAL(%, false);
    }
}

BUILTIN("<=")
{
    BUILTIN_OP_COMPARE(<=);
}

BUILTIN(">=")
{
    BUILTIN_OP_COMPARE(>=);
}

BUILTIN("<")
{
    BUILTIN_OP_COMPARE(<);
}

BUILTIN(">")
{
    BUILTIN_OP_COMPARE(>);
}

BUILTIN("=")
{
    CHECK_ARGS_IS(2);
    const lclValue* lhs = (*argsBegin++).ptr();
    const lclValue* rhs = (*argsBegin++).ptr();

    return lcl::boolean(lhs->isEqualTo(rhs));
}

BUILTIN("/=")
{
    CHECK_ARGS_IS(2);
    const lclValue* lhs = (*argsBegin++).ptr();
    const lclValue* rhs = (*argsBegin++).ptr();

    return lcl::boolean(!lhs->isEqualTo(rhs));
}

BUILTIN("~ ")
{
    CHECK_ARGS_IS(1);
    if (FLOAT_PTR)
    {
        return lcl::nilValue();
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::integer(~lhs->value());
    }
}

BUILTIN("1+")
{
    CHECK_ARGS_IS(1);
    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        return lcl::ldouble(lhs->value()+1);
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::integer(lhs->value()+1);
    }
}

BUILTIN("1-")
{
    CHECK_ARGS_IS(1);
    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        return lcl::ldouble(lhs->value()-1);
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::integer(lhs->value()-1);
    }
}

BUILTIN("abs")
{
    CHECK_ARGS_IS(1);
    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        return lcl::ldouble(abs(lhs->value()));
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::integer(abs(lhs->value()));
    }
}

BUILTIN("acad_colordlg")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    AG_INT(color);
    bool by = true;

    if (args == 2 && NIL_PTR)
    {
        by = false;
    }

    int result;
    return RS_SCRIPTINGAPI->colorDialog(color->value(),
                                        by,
                                        result) ? lcl::integer(result) : lcl::nilValue();
}

BUILTIN("acad_truecolordlg")
{
    int args = CHECK_ARGS_BETWEEN(1, 3);
    int tcolor = -1, color = -1, tbycolor = -1, bycolor = -1;
    bool allowbylayer = true;
    ARG(lclSequence, seq);

    if(!seq->isDotted())
        return lcl::nilValue();

    const lclInteger* gc = DYNAMIC_CAST(lclInteger, seq->item(0));
    const lclInteger* c = DYNAMIC_CAST(lclInteger, seq->item(2));

    if(gc->value() == 52)
        color = c->value();

    if(gc->value() == 420)
        tcolor = c->value();

    if (args >= 2 && NIL_PTR)
    {
        allowbylayer = false;
    }

    if (args == 3)
    {
        ARG(lclSequence, byColor);
        const lclInteger* bygc = DYNAMIC_CAST(lclInteger, byColor->item(0));
        const lclInteger* byc = DYNAMIC_CAST(lclInteger, byColor->item(2));

        if(bygc->value() == 52)
            bycolor = byc->value();

        if(byc->value() == 420)
            tbycolor = byc->value();
    }

    int result, tresult;
    bool take = RS_SCRIPTINGAPI->trueColorDialog(tresult,
                                                 result,
                                                 tcolor,
                                                 color,
                                                 allowbylayer,
                                                 tbycolor,
                                                 bycolor
                                                 );

    if (take)
    {
        lclValueVec* list = new lclValueVec(0);

        if (result != -1)
        {
            lclValueVec* dotted = new lclValueVec(3);
            dotted->at(0) = new lclInteger(52);
            dotted->at(1) = new lclSymbol(".");
            dotted->at(2) = new lclInteger(result);
            list->push_back(new lclList(dotted));
        }

        if (tresult != -1)
        {
            lclValueVec* tdotted = new lclValueVec(3);
            tdotted->at(0) = new lclInteger(420);
            tdotted->at(1) = new lclSymbol(".");
            tdotted->at(2) = new lclInteger(tresult);
            list->push_back(new lclList(tdotted));
        }

        return lcl::list(list);
    }

    return lcl::nilValue();
}

BUILTIN("action_tile") {
    CHECK_ARGS_IS(2);
    ARG(lclString, id);
    ARG(lclString, action);

    return RS_SCRIPTINGAPI->actionTile(id->value().c_str(),
                                       action->value().c_str()) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("add_list")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, val);

    std::string result;
    return RS_SCRIPTINGAPI->addList(val->value().c_str(),
                                    result) ? lcl::string(result) : lcl::nilValue();
}

BUILTIN("alert")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, msg);

    RS_SCRIPTINGAPI->msgInfo(msg->value().c_str());
    return lcl::nilValue();
}

static bool extractPoint(const lclSequence* ptn, RS_Vector& out, bool allow2D = true)
{
    int cnt = ptn->count();
    if (cnt < 2 || (!allow2D && cnt < 3)) {
        return false;
    }
    auto getCoord = [](lclValuePtr item) -> double {
        CHECK_IS_NUMBER(item);
        if (item->type() == LCLTYPE::INT) {
            return double(VALUE_CAST(lclInteger, item)->value());
        }
        return VALUE_CAST(lclDouble, item)->value();
    };
    out.x = getCoord(ptn->item(0));
    out.y = getCoord(ptn->item(1));
    out.z = (cnt >= 3) ? getCoord(ptn->item(2)) : 0.0;
    out.valid = true;
    return true;
}

BUILTIN("angle")
{
    CHECK_ARGS_IS(2);
    ARG(lclSequence, pnt1);
    ARG(lclSequence, pnt2);
    RS_Vector p1, p2;
    LCL_CHECK(extractPoint(pnt1, p1) && extractPoint(pnt2, p2), "Invalid point format");
    return lcl::ldouble(std::atan2(p2.y - p1.y, p2.x - p1.x));
}

BUILTIN("apply")
{
    CHECK_ARGS_AT_LEAST(2);
    lclValuePtr op = *argsBegin++; // this gets checked in APPLY

    // both LISPs
    if (op->type() == LCLTYPE::SYM ||
        op->type() == LCLTYPE::LIST) {
        op = EVAL(op, NULL);
    }

    // Copy the first N-1 arguments in.
    lclValueVec args(argsBegin, argsEnd-1);

    // Then append the argument as a list.
    const lclSequence* lastArg = VALUE_CAST(lclSequence, *(argsEnd-1));
    const int length = lastArg->count();
    for (int i = 0; i < length; i++) {
        args.push_back(lastArg->item(i));
    }

    return APPLY(op, args.begin(), args.end());
}

BUILTIN("ascii")
{
    CHECK_ARGS_IS(1);
    const lclValuePtr arg = *argsBegin++;

    if (const lclString* s = DYNAMIC_CAST(lclString, arg))
    {
        return lcl::integer(int(s->value().c_str()[0]));
    }

    return lcl::integer(0);
}

BUILTIN("assoc")
{
    CHECK_ARGS_AT_LEAST(1);
    if (argsBegin->ptr()->type() != LCLTYPE::MAP) {
        CHECK_ARGS_IS(2);
        lclValuePtr op = *argsBegin++;
        if (*argsBegin == lcl::nilValue()) {
            return lcl::nilValue();
        }
        ARG(lclSequence, seq);

        String targetKey = op->print(true);
        for (int i = 0; i < seq->count(); i++) {
            if (const lclSequence* itemSeq = DYNAMIC_CAST(lclSequence, seq->item(i))) {
                if (!itemSeq->isEmpty() && itemSeq->item(0)->print(true) == targetKey) {
                    return seq->item(i);
                }
            }
        }
        return lcl::nilValue();
    }
    ARG(lclHash, hash);
    return hash->assoc(argsBegin, argsEnd);
}


BUILTIN("atan")
{
    BUILTIN_FUNCTION(atan);
}

BUILTIN("atof")
{
    CHECK_ARGS_IS(1);
    const lclValuePtr arg = *argsBegin++;

    if (const lclString* s = DYNAMIC_CAST(lclString, arg))
    {
        if(std::regex_match(s->value().c_str(), intRegex) ||
            std::regex_match(s->value().c_str(), floatRegex))
            {
                return lcl::ldouble(atof(s->value().c_str()));
            }
    }
    return lcl::ldouble(0);
}

BUILTIN("atoi")
{
    CHECK_ARGS_IS(1);
    const lclValuePtr arg = *argsBegin++;

    if (const lclString* s = DYNAMIC_CAST(lclString, arg))
    {
        if (std::regex_match(s->value().c_str(), intRegex))
        {
            return lcl::integer(atoi(s->value().c_str()));
        }
        if (std::regex_match(s->value().c_str(), floatRegex))
        {
            return lcl::integer(atoi(std::regex_replace(s->value().c_str(),
                                                        floatPointRegex, "").c_str()));
        }
    }
    return lcl::integer(0);
}

BUILTIN("atom")
{
    CHECK_ARGS_IS(1);

    return lcl::atom(*argsBegin);
}

BUILTIN("boolean?")
{
    CHECK_ARGS_IS(1);
    {
        return lcl::boolean(argsBegin->ptr()->type() == LCLTYPE::BOOLEAN);
    }
}

BUILTIN("bound?")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, replEnv)->print(true) == "nil")
    {
        return lcl::falseValue();
    }
    else
    {
        const lclSymbol* sym = DYNAMIC_CAST(lclSymbol, *argsBegin);
        if(!sym)
        {
            return lcl::falseValue();
        }
        else
        {
            if (replEnv->get(sym->value()) == lcl::nilValue())
            {
                return lcl::falseValue();
            }
        }
    }
    return lcl::trueValue();
}

BUILTIN("boundp")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, replEnv)->print(true) == "nil")
    {
        return lcl::nilValue();
    }
    else
    {
        const lclSymbol* sym = DYNAMIC_CAST(lclSymbol, *argsBegin);
        if(!sym)
        {
            return lcl::nilValue();
        }
        else
        {
            if (replEnv->get(sym->value()) == lcl::nilValue())
            {
                return lcl::nilValue();
            }
        }
    }
    return lcl::trueValue();
}

BUILTIN("car")
{
    CHECK_ARGS_IS(1);
#if 0
    // clojure?
    if (*argsBegin == lcl::nilValue()) {
        return lcl::list(new lclValueVec(0));
    }
#endif
    ARG(lclSequence, seq);
    if(!seq->count())
    {
        return lcl::nilValue();
    }

    return seq->first();
}

#if 0
BUILTIN("cadr")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    if(0 < seq->count())
    {
        return lcl::nilValue();
    }

    return seq->item(1);
}

BUILTIN("caddr")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    LCL_CHECK(2 < seq->count(), "Index out of range");

    return seq->item(2);
}
#endif

BUILTIN("cdr")
{
    CHECK_ARGS_IS(1);

    if (*argsBegin == lcl::nilValue()) {
        return lcl::list(new lclValueVec(0));
    }

    ARG(lclSequence, seq);

    if(!seq->count())
    {
        return lcl::nilValue();
    }

    if (seq->isDotted()) {
            return seq->dotted();
    }

    return seq->rest();
}

BUILTIN("chr")
{
    CHECK_ARGS_IS(1);
    unsigned char sign = 0;

    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        auto sign64 = static_cast<int>(lhs->value());
        sign = itoa64(sign64);
    }
    else
    {
        ADD_INT_VAL(*lhs)
        sign = itoa64(lhs->value());
    }

    return lcl::string(String(1 , sign));
}

BUILTIN("close")
{
    CHECK_ARGS_IS(1);
    ARG(lclFile, pf);

    return pf->close();
}

BUILTIN("command")
{
    CHECK_ARGS_AT_LEAST(1);

    for (auto it = argsBegin; it != argsEnd; ++it)
    {
        switch (it->ptr()->type())
        {
            case LCLTYPE::STR:
            {
                const lclString* s = DYNAMIC_CAST(lclString, *it);
                RS_SCRIPTINGAPI->command(QString::fromStdString(s->value()));
                break;
            }
            case LCLTYPE::LIST:
            {
                const lclSequence* l = DYNAMIC_CAST(lclSequence, *it);
                if (!l || l->isEmpty()) {
                    // nil / () entspricht Enter ""
                    RS_SCRIPTINGAPI->command("");
                    break;
                }
                // Punkt-Liste (x y [z]) -> "x,y" (nur X und Y an LibreCAD-Kommandozeile)
                int coordCount = std::min(l->count(), 2);
                QString ptCmd;
                for (int i = 0; i < coordCount; ++i) {
                    ptCmd += QString::fromStdString(l->item(i)->print(true));
                    if (i < coordCount - 1) {
                        ptCmd += ",";
                    }
                }
                RS_SCRIPTINGAPI->command(ptCmd);
                break;
            }
            case LCLTYPE::INT:
            case LCLTYPE::REAL:
            {
                RS_SCRIPTINGAPI->command(QString::fromStdString(it->ptr()->print(true)));
                break;
            }
            case LCLTYPE::SYM:
            {
                const String sym = it->ptr()->print(true);
                if (sym == "nil" || sym == "NIL") {
                    RS_SCRIPTINGAPI->command("");
                } else if (sym == "PAUSE" || sym == "pause") {
                    RS_SCRIPTINGAPI->command("\\");
                } else {
                    RS_SCRIPTINGAPI->command(QString::fromStdString(sym));
                }
                break;
            }
            default:
                break;
        }
    }
    return lcl::nilValue();
}

BUILTIN("concat")
{
    Q_UNUSED(name);
    int count = 0;
    for (auto it = argsBegin; it != argsEnd; ++it) {
        const lclSequence* seq = VALUE_CAST(lclSequence, *it);
        const int length = seq->count();
        count += length;
    }

    lclValueVec* items = new lclValueVec(count);
    int offset = 0;
    for (auto it = argsBegin; it != argsEnd; ++it) {
        const lclSequence* seq = STATIC_CAST(lclSequence, *it);
        const int length = seq->count();
        std::copy(seq->begin(), seq->end(), items->begin() + offset);
        offset += length;
    }

    return lcl::list(items);
}
#if 1
BUILTIN("bla")
{
    CHECK_ARGS_IS(0);

    RS_Graphic *graphic = RS_SCRIPTINGAPI->getGraphic();

    if(!graphic)
    {
        return lcl::nilValue();
    }

    QHash<QString, RS_Variable>vars = graphic->getVariableDict();
    QHash<QString, RS_Variable>::iterator it = vars.begin();

    RS_Vector v;

    int n = 0;
    while (it != vars.end())
    {
        qDebug() << "[SYSVAR]:" << n++ << it.key();
#if 1
        switch (it.value().getType())
        {
        case RS2::VariableInt:
            qDebug() << "value:" << it.value().getInt();
            // it.value().getCode());
            break;
        case RS2::VariableDouble:
            qDebug() << "value:" << it.value().getDouble();
            // it.value().getCode());
            break;
        case RS2::VariableString:
            qDebug() << "value:" << it.value().getString();
            // it.value().getString().toUtf8().data(); it.value().getCode();
            break;
        case RS2::VariableVector:
            v = it.value().getVector();
            qDebug() << "value:" << v.x << "," << v.y << "," << v.z;
            // it.key().toStdString(), DRW_Coord(v.x, v.y, v.z); it.value().getCode());
            break;
        default:
            break;
        }
#endif
        ++it;
    }

    return lcl::nilValue();
    //return BUILIN_ALIAS(543);
    //return builtIn540(name, argsBegin, argsEnd);
}
#endif
BUILTIN("conj")
{
    CHECK_ARGS_AT_LEAST(1);
    ARG(lclSequence, seq);

    return seq->conj(argsBegin, argsEnd);
}

BUILTIN("cons")
{
    CHECK_ARGS_IS(2);
    lclValuePtr first = *argsBegin++;
    lclValuePtr second = *argsBegin;

    if (second->type() == LCLTYPE::INT ||
        second->type() == LCLTYPE::REAL ||
        second->type() == LCLTYPE::STR)
    {
        lclValueVec* items = new lclValueVec(3);
        items->at(0) = first;
        items->at(1) = new lclSymbol(".");
        items->at(2) = second;
        return lcl::list(items);
    }

    ARG(lclSequence, rest);

    lclValueVec* items = new lclValueVec(1 + rest->count());
    items->at(0) = first;
    std::copy(rest->begin(), rest->end(), items->begin() + 1);

    return lcl::list(items);
}

BUILTIN("contains?")
{
    CHECK_ARGS_IS(2);
    if (*argsBegin == lcl::nilValue()) {
        return *argsBegin;
    }
    ARG(lclHash, hash);
    return lcl::boolean(hash->contains(*argsBegin));
}

BUILTIN("copyright")
{
    CHECK_ARGS_IS(0);
    std::cout << RS_SCRIPTINGAPI->copyright();

    return lcl::nilValue();
}

BUILTIN("cos")
{
    BUILTIN_FUNCTION(cos);
}

BUILTIN("count")
{
    CHECK_ARGS_IS(1);
    if (*argsBegin == lcl::nilValue()) {
        return lcl::integer(0);
    }

    ARG(lclSequence, seq);
    return lcl::integer(seq->count());
}

BUILTIN("credits")
{
    CHECK_ARGS_IS(0);
    std::cout << RS_SCRIPTINGAPI->credits();
    return lcl::nilValue();
}

BUILTIN("deref")
{
    CHECK_ARGS_IS(1);
    ARG(lclAtom, atom);

    return atom->deref();
}

BUILTIN("dimx_tile")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, key);

    int x;
    return RS_SCRIPTINGAPI->dimxTile(key->value().c_str(), x) ? lcl::integer(x) : lcl::nilValue();
}

BUILTIN("dimy_tile")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, key);

    int y;
    return RS_SCRIPTINGAPI->dimyTile(key->value().c_str(), y) ? lcl::integer(y) : lcl::nilValue();
}

BUILTIN("dissoc")
{
    CHECK_ARGS_AT_LEAST(1);
    ARG(lclHash, hash);

    return hash->dissoc(argsBegin, argsEnd);
}

BUILTIN("done_dialog") {
    int args = CHECK_ARGS_BETWEEN(0, 1);
    int result = -1;
    int x, y;

    if (args == 1)
    {
        AG_INT(val);
        result = val->value();
    }

    if (RS_SCRIPTINGAPI->doneDialog(result, x, y))
    {
        lclValueVec* items = new lclValueVec(2);
        items->at(0) = lcl::integer(x);
        items->at(1) = lcl::integer(y);
        return lcl::list(items);
    }

    return lcl::nilValue();
}

BUILTIN("empty?")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    return lcl::boolean(seq->isEmpty());
}

BUILTIN("end_image")
{
    CHECK_ARGS_IS(0);

    RS_SCRIPTINGAPI->endImage();

    return lcl::nilValue();
}

BUILTIN("end_list")
{
    CHECK_ARGS_IS(0);

    RS_SCRIPTINGAPI->endList();

    return lcl::nilValue();
}

BUILTIN("entdel")
{
    CHECK_ARGS_IS(1);
    ARG(lclEname, en);

    return RS_SCRIPTINGAPI->entdel(en->value()) ? lcl::ename(en->value()) : lcl::nilValue();
}

BUILTIN("entget")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    ARG(lclEname, en);
    std::vector<QString> apps;
    if (args == 2) {
        if (const lclSequence* seq = DYNAMIC_CAST(lclSequence, *argsBegin)) {
            for (int i = 0; i < seq->count(); ++i) {
                if (const lclString* s = DYNAMIC_CAST(lclString, seq->item(i))) {
                    apps.push_back(QString::fromStdString(s->value()));
                }
            }
        } else if (const lclString* s = DYNAMIC_CAST(lclString, *argsBegin)) {
            apps.push_back(QString::fromStdString(s->value()));
        }
    }
    return entget(en, apps);
}

BUILTIN("run-script")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    return RS_SCRIPTINGAPI->runScript(QString::fromStdString(path->value()))
        ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("script")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    return RS_SCRIPTINGAPI->runScript(QString::fromStdString(path->value()))
        ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("get-patterns")
{
    CHECK_ARGS_IS(0);
    auto names = RS_SCRIPTINGAPI->getPatternNames();
    lclValueVec* items = new lclValueVec(names.size());
    for (size_t i = 0; i < names.size(); ++i) {
        (*items)[i] = lcl::string(names[i]);
    }
    return lcl::list(items);
}

BUILTIN("regapp")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, appName);
    return RS_SCRIPTINGAPI->regapp(QString::fromStdString(appName->value()))
        ? lcl::string(appName->value()) : lcl::nilValue();
}

BUILTIN("entlast")
{
    CHECK_ARGS_IS(0);

    unsigned int id = RS_SCRIPTINGAPI->entlast();

    return id > 0 ? lcl::ename(id) : lcl::nilValue();
}

BUILTIN("entmake")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    const int length = seq->count();
    lclValueVec* items = new lclValueVec(length);
    std::copy(seq->begin(), seq->end(), items->begin());

    RS_ScriptingApiData apiData;

    if (!getApiData(items, apiData) || apiData.etype == "")
    {
        return lcl::nilValue();
    }

    if (RS_SCRIPTINGAPI->entmake(apiData))
    {
        lclEname *en = new lclEname(RS_SCRIPTINGAPI->entlast());
        return entget(en);
    }

    return lcl::nilValue();
}

BUILTIN("entmod")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    unsigned int entityId = 0;
    const int length = seq->count();

    for (int i = 0; i < length; i++)
    {
        const lclList *list = VALUE_CAST(lclList, seq->item(i));

        if (list->isDotted() && list->item(0)->print(true) == "-1")
        {
            const lclEname *ename = VALUE_CAST(lclEname, list->item(2));
            entityId = ename->value();
            break;
        }
    }

    if (entityId == 0)
    {
        return lcl::nilValue();
    }

    lclValueVec* items = new lclValueVec(length);
    std::copy(seq->begin(), seq->end(), items->begin());

    RS_ScriptingApiData apiData;
    RS_EntityContainer* entityContainer = RS_SCRIPTINGAPI->getContainer();

    if(entityContainer->count())
    {
        for (auto entity: *entityContainer)
        {
            if (entity->getId() == entityId)
            {
                apiData.pen = entity->getPen(false);

                if (!getApiData(items, apiData) || apiData.id.empty())
                {
                    return lcl::nilValue();
                }

                if (RS_SCRIPTINGAPI->entmod(entity, apiData))
                {
                    lclEname *en = new lclEname(apiData.id.front());
                    return entget(en);
                }
            }
        }
    }

    return lcl::nilValue();
}

BUILTIN("entnext")
{
    int args = CHECK_ARGS_BETWEEN(0, 1);
    unsigned int id = 0;

    if (args == 0)
    {
        id = RS_SCRIPTINGAPI->entnext();
    }
    else
    {
        ARG(lclEname, en);
        id = RS_SCRIPTINGAPI->entnext(en->value());
    }

    return id > 0 ? lcl::ename(id) : lcl::nilValue();
}

BUILTIN("entsel")
{
    int args = CHECK_ARGS_BETWEEN(0, 1);
    QString prompt = "";
    unsigned long id;
    RS_Vector result;

    if (args == 1 && !NIL_PTR)
    {
        ARG(lclString, str);
        prompt = str->value().c_str();
    }

    if (RS_SCRIPTINGAPI->entsel(Lisp_CommandEdit, QObject::tr(qUtf8Printable(prompt)), id, result))
    {
        lclValueVec *ptn = new lclValueVec(3);
        ptn->at(0) = lcl::ldouble(result.x);
        ptn->at(1) = lcl::ldouble(result.y);
        ptn->at(2) = lcl::ldouble(result.z);

        lclValueVec *res = new lclValueVec(2);
        res->at(0) = lcl::ename(id);
        res->at(1) = lcl::list(ptn);

        return lcl::list(res);
    }

    return lcl::nilValue();
}

BUILTIN("eval")
{
    CHECK_ARGS_IS(1);
    return EVAL(*argsBegin, NULL);
}

BUILTIN("exit")
{
    CHECK_ARGS_IS(0);

    throw -1;

    return lcl::nilValue();
}

BUILTIN("exp")
{
    BUILTIN_FUNCTION(exp);
}

BUILTIN("expt")
{
    CHECK_ARGS_IS(2);

    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        argsBegin++;
        if (FLOAT_PTR)
        {
            ADD_FLOAT_VAL(*rhs)
            return lcl::ldouble(pow(lhs->value(),
                                    rhs->value()));
        }
        else
        {
            ADD_INT_VAL(*rhs)
            return lcl::ldouble(pow(lhs->value(),
                                    double(rhs->value())));
        }
    }
    else
    {
        ADD_INT_VAL(*lhs)
        argsBegin++;
        if (FLOAT_PTR)
        {
            ADD_FLOAT_VAL(*rhs)
            return lcl::ldouble(pow(double(lhs->value()),
                                    rhs->value()));
        }
        else
        {
            ADD_INT_VAL(*rhs)
            auto result = static_cast<int>(pow(double(lhs->value()),
                                    double(rhs->value())));
            return lcl::integer(result);
        }
    }
}

BUILTIN("fill_image")
{
    CHECK_ARGS_IS(5);
    AG_INT(x);
    AG_INT(y);
    AG_INT(width);
    AG_INT(height);
    AG_INT(color);

    return RS_SCRIPTINGAPI->fillImage(x->value(),
                                      y->value(),
                                      width->value(),
                                      height->value(),
                                      color->value()) ? lcl::integer(color->value()) : lcl::nilValue();
}

BUILTIN("first")
{
    CHECK_ARGS_IS(1);
    if (*argsBegin == lcl::nilValue()) {
        return lcl::nilValue();
    }
    ARG(lclSequence, seq);
    return seq->first();
}

BUILTIN("fix")
{
    CHECK_ARGS_IS(1);

    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        return lcl::integer(floor(lhs->value()));
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::integer(lhs->value());
    }
}

BUILTIN("float")
{
    CHECK_ARGS_IS(1);

    if (FLOAT_PTR)
    {
        ADD_FLOAT_VAL(*lhs)
        return lcl::ldouble(lhs->value());
    }
    else
    {
        ADD_INT_VAL(*lhs)
        return lcl::ldouble(double(lhs->value()));
    }
}

BUILTIN("fn?")
{
    CHECK_ARGS_IS(1);
    lclValuePtr arg = *argsBegin++;

    // Lambdas are functions, unless they're macros.
    if (const lclLambda* lambda = DYNAMIC_CAST(lclLambda, arg)) {
        return lcl::boolean(!lambda->isMacro());
    }
    // Builtins are functions.
    return lcl::boolean(DYNAMIC_CAST(lclBuiltIn, arg));
}

BUILTIN("gcd")
{
    CHECK_ARGS_IS(2);
    AG_INT(first);
    AG_INT(second);

    return lcl::integer(std::gcd(first->value(), second->value()));
}

BUILTIN("get")
{
    CHECK_ARGS_IS(2);
    if (*argsBegin == lcl::nilValue()) {
        return *argsBegin;
    }
    ARG(lclHash, hash);
    return hash->get(*argsBegin);
}

BUILTIN("get_attr")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, key);
    ARG(lclString, attr);
    std::string result;

    return RS_SCRIPTINGAPI->getAttr(key->value().c_str(),
                                    attr->value().c_str(), result) ? lcl::string(result) : lcl::nilValue();
}

BUILTIN("get_tile")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, key);
    std::string result;

    return RS_SCRIPTINGAPI->getTile(key->value().c_str(),
                                    result) ? lcl::string(result) : lcl::nilValue();
}


BUILTIN("getangle")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    QString prompt = "";
    double x=0.0, y=0.0, z=0.0;
    double radius;
    bool ref = false;

    if (args >= 1)
    {
        if (NIL_PTR)
        {
            argsBegin++;
        }

        if (argsBegin->ptr()->type() == LCLTYPE::STR)
        {
            ARG(lclString, msg);
            prompt = QObject::tr(msg->value().c_str());
        }

        if (argsBegin->ptr()->type() == LCLTYPE::LIST)
        {
            ref = true;
            ARG(lclSequence, ptn);
            if (ptn->count() == 2)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }
                }
            }

            if (ptn->count() == 3)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT) &&
                    (ptn->item(2)->type() == LCLTYPE::REAL || ptn->item(2)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }

                    if (ptn->item(2)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Z = VALUE_CAST(lclDouble, ptn->item(2));
                        z = Z->value();
                    }
                    if (ptn->item(2)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Z = VALUE_CAST(lclInteger, ptn->item(2));
                        z = double(Z->value());
                    }
                }
            }
        }
    }

    return RS_SCRIPTINGAPI->getAngle(Lisp_CommandEdit,
                                    qUtf8Printable(prompt),
                                    ref ? RS_Vector(x, y, z) : RS_Vector(),
                                    radius) ? lcl::ldouble(radius) : lcl::nilValue();
}

BUILTIN("getcorner")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    QString prompt = "";
    double x=0.0, y=0.0, z=0.0;
    ARG(lclSequence, ptn);

    if (ptn->count() == 2)
    {
        if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
            (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT))
        {
            if (ptn->item(0)->type() == LCLTYPE::REAL)
            {
                const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                x = X->value();
            }
            if (ptn->item(0)->type() == LCLTYPE::INT)
            {
                const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                x = double(X->value());
            }
            if (ptn->item(1)->type() == LCLTYPE::REAL)
            {
                const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                y = Y->value();
            }
            if (ptn->item(1)->type() == LCLTYPE::INT)
            {
                const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                y = double(Y->value());
            }
        }
    }

    if (ptn->count() == 3)
    {
        if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
            (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT) &&
            (ptn->item(2)->type() == LCLTYPE::REAL || ptn->item(2)->type() == LCLTYPE::INT))
        {
            if (ptn->item(0)->type() == LCLTYPE::REAL)
            {
                const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                x = X->value();
            }
            if (ptn->item(0)->type() == LCLTYPE::INT)
            {
                const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                x = double(X->value());
            }
            if (ptn->item(1)->type() == LCLTYPE::REAL)
            {
                const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                y = Y->value();
            }
            if (ptn->item(1)->type() == LCLTYPE::INT)
            {
                const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                y = double(Y->value());
            }

            if (ptn->item(2)->type() == LCLTYPE::REAL)
            {
                const lclDouble *Z = VALUE_CAST(lclDouble, ptn->item(2));
                z = Z->value();
            }
            if (ptn->item(2)->type() == LCLTYPE::INT)
            {
                const lclInteger *Z = VALUE_CAST(lclInteger, ptn->item(2));
                z = double(Z->value());
            }
        }
    }

    if (args > 1)
    {
        ARG(lclString, msg);
        prompt = QObject::tr(msg->value().c_str());
    }

    RS_Vector result = RS_SCRIPTINGAPI->getCorner(Lisp_CommandEdit, qUtf8Printable(prompt), RS_Vector(x, y, z));

    if (result.valid)
    {
        lclValueVec *pt = new lclValueVec(3);
                    pt->at(0) = lcl::ldouble(result.x);
                    pt->at(1) = lcl::ldouble(result.y);
                    pt->at(2) = lcl::ldouble(result.z);

        return lcl::list(pt);
    }

    return lcl::nilValue();
}

BUILTIN("getdist")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    QString prompt = "";
    double x=0.0, y=0.0, z=0.0;
    double distance;
    bool ref = false;

    if (args >= 1)
    {
        if (NIL_PTR)
        {
            argsBegin++;
        }

        if (argsBegin->ptr()->type() == LCLTYPE::LIST)
        {
            ref = true;
            ARG(lclSequence, ptn);
            if (ptn->count() == 2)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }
                }
            }

            if (ptn->count() == 3)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT) &&
                    (ptn->item(2)->type() == LCLTYPE::REAL || ptn->item(2)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }

                    if (ptn->item(2)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Z = VALUE_CAST(lclDouble, ptn->item(2));
                        z = Z->value();
                    }
                    if (ptn->item(2)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Z = VALUE_CAST(lclInteger, ptn->item(2));
                        z = double(Z->value());
                    }
                }
            }
        }

        if ((!ref && args == 1) || (args == 2))
        {
            ARG(lclString, msg);
            prompt = QObject::tr(msg->value().c_str());
        }
    }

    return RS_SCRIPTINGAPI->getDist(Lisp_CommandEdit,
                                    qUtf8Printable(prompt),
                                    ref ? RS_Vector(x, y, z) : RS_Vector(),
                                    distance) ? lcl::ldouble(distance) : lcl::nilValue();
}

BUILTIN("getenv")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);

    if (const char* env_p = std::getenv(str->value().c_str())) {
        String env = env_p;
        return lcl::string(env);
    }
    return lcl::nilValue();
}

BUILTIN("getfiled")
{
    CHECK_ARGS_IS(4);
    ARG(lclString, title);
    ARG(lclString, def);
    ARG(lclString, ext);
    ARG(lclInteger, flags);
    String filename;

    return RS_SCRIPTINGAPI->getFiled(title->value().c_str(),
                                     def->value().c_str(),
                                     ext->value().c_str(),
                                     flags->value(),
                                     filename) ? lcl::string(filename) : lcl::nilValue();
}

BUILTIN("getint")
{
    int args = CHECK_ARGS_BETWEEN(0, 1);
    int result;
    QString prompt = "";

    if (args == 1)
    {
        ARG(lclString, str);
        prompt = str->value().c_str();
    }

    return RS_SCRIPTINGAPI->getInteger(Lisp_CommandEdit,
                                    qUtf8Printable(prompt),
                                    result) ? lcl::integer(result) : lcl::nilValue();
}

BUILTIN("getkword") {
    int args = CHECK_ARGS_BETWEEN(0, 1);
    QString prompt = "";
    String result;

    if (args == 1)
    {
        ARG(lclString, str);
        prompt = str->value().c_str();
    }

    return RS_SCRIPTINGAPI->getKeyword(Lisp_CommandEdit,
                                      qUtf8Printable(prompt),
                                      result) ? lcl::string(result) : lcl::nilValue();

}

BUILTIN("getorient")
{
    /*
     * independent of the variables ANGDIR
     *
     * getangle to getorient
     * is only set as alias
     * nomaly depends of the variables ANGDIR
     * but is not implemented yet
     *
     */

    int args = CHECK_ARGS_BETWEEN(0, 2);
    QString prompt = "";
    double x=0.0, y=0.0, z=0.0;
    double radius;
    bool ref = false;

    if (args >= 1)
    {
        if (NIL_PTR)
        {
            argsBegin++;
        }

        if (argsBegin->ptr()->type() == LCLTYPE::STR)
        {
            ARG(lclString, msg);
            prompt = QObject::tr(msg->value().c_str());
        }

        if (argsBegin->ptr()->type() == LCLTYPE::LIST)
        {
            ref = true;
            ARG(lclSequence, ptn);
            if (ptn->count() == 2)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }
                }
            }

            if (ptn->count() == 3)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT) &&
                    (ptn->item(2)->type() == LCLTYPE::REAL || ptn->item(2)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }

                    if (ptn->item(2)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Z = VALUE_CAST(lclDouble, ptn->item(2));
                        z = Z->value();
                    }
                    if (ptn->item(2)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Z = VALUE_CAST(lclInteger, ptn->item(2));
                        z = double(Z->value());
                    }
                }
            }
        }
    }

    return RS_SCRIPTINGAPI->getOrient(Lisp_CommandEdit,
                                    qUtf8Printable(prompt),
                                    ref ? RS_Vector(x, y, z) : RS_Vector(),
                                    radius) ? lcl::ldouble(radius) : lcl::nilValue();
}

BUILTIN("getpoint")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    QString prompt = "";
    double x, y, z= 0.0;
    bool ref = false;

    if (args >= 1)
    {
        if (NIL_PTR)
        {
            argsBegin++;
        }

        if (argsBegin->ptr()->type() == LCLTYPE::STR)
        {
            ARG(lclString, msg);
            prompt = QObject::tr(msg->value().c_str());
        }

        if (argsBegin->ptr()->type() == LCLTYPE::LIST)
        {
            ref = true;
            ARG(lclSequence, ptn);
            if (ptn->count() == 2)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }
                }
            }

            if (ptn->count() == 3)
            {
                if ((ptn->item(0)->type() == LCLTYPE::REAL || ptn->item(0)->type() == LCLTYPE::INT) &&
                    (ptn->item(1)->type() == LCLTYPE::REAL || ptn->item(1)->type() == LCLTYPE::INT) &&
                    (ptn->item(2)->type() == LCLTYPE::REAL || ptn->item(2)->type() == LCLTYPE::INT))
                {
                    if (ptn->item(0)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *X = VALUE_CAST(lclDouble, ptn->item(0));
                        x = X->value();
                    }
                    if (ptn->item(0)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *X = VALUE_CAST(lclInteger, ptn->item(0));
                        x = double(X->value());
                    }
                    if (ptn->item(1)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Y = VALUE_CAST(lclDouble, ptn->item(1));
                        y = Y->value();
                    }
                    if (ptn->item(1)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Y = VALUE_CAST(lclInteger, ptn->item(1));
                        y = double(Y->value());
                    }

                    if (ptn->item(2)->type() == LCLTYPE::REAL)
                    {
                        const lclDouble *Z = VALUE_CAST(lclDouble, ptn->item(2));
                        z = Z->value();
                    }
                    if (ptn->item(2)->type() == LCLTYPE::INT)
                    {
                        const lclInteger *Z = VALUE_CAST(lclInteger, ptn->item(2));
                        z = double(Z->value());
                    }
                }
            }
        }
    }

    RS_Vector result = RS_SCRIPTINGAPI->getPoint(Lisp_CommandEdit, qUtf8Printable(prompt), ref ? RS_Vector(x, y, z) : RS_Vector());

    if (result.valid)
    {
        lclValueVec *pt = new lclValueVec(3);
                    pt->at(0) = lcl::ldouble(result.x);
                    pt->at(1) = lcl::ldouble(result.y);
                    pt->at(2) = lcl::ldouble(result.z);

        return lcl::list(pt);
    }

    return lcl::nilValue();
}

BUILTIN("getreal")
{
    int args = CHECK_ARGS_BETWEEN(0, 1);
    double result;
    QString prompt = "";

    if (args == 1)
    {
        ARG(lclString, str);
        prompt = str->value().c_str();
    }

    return RS_SCRIPTINGAPI->getReal(Lisp_CommandEdit,
                                    qUtf8Printable(prompt),
                                    result) ? lcl::ldouble(result) : lcl::nilValue();
}

BUILTIN("getstring")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    String result;
    QString prompt = "";
    bool cr = false;

    if (args == 2)
    {
        if(TRUE_PTR && T_PTR)
        {
            cr = true;
        }
        argsBegin++;
    }
    if (args >= 1)
    {
        ARG(lclString, str);
        prompt = str->value().c_str();
    }

    return RS_SCRIPTINGAPI->getString(Lisp_CommandEdit,
                                      cr,
                                      qUtf8Printable(prompt),
                                      result) ? lcl::string(result) : lcl::nilValue();

}

BUILTIN("getvar") {
    CHECK_ARGS_IS(1);

    ARG(lclString, var);

    return getvar(var->value());
}

BUILTIN("grdraw") {
    int args = CHECK_ARGS_BETWEEN(3, 4);

    ARG(lclSequence, start);
    ARG(lclSequence, end);
    ARG(lclInteger, color);
    bool highlight = false;

    RS_Vector startPnt, endPnt;

    if (args == 4)
    {
       ARG(lclInteger, hlight);
       if (hlight->value())
       {
           highlight = true;
       }
    }

    if (start->count() < 2)
    {
        return lcl::nilValue();
    }

    if (start->item(0)->type() == LCLTYPE::REAL)
    {
        const lclDouble *X = VALUE_CAST(lclDouble, start->item(0));
        startPnt.x = X->value();
    }
    if (start->item(0)->type() == LCLTYPE::INT)
    {
        const lclInteger *X = VALUE_CAST(lclInteger, start->item(0));
        startPnt.x = double(X->value());
    }
    if (start->item(1)->type() == LCLTYPE::REAL)
    {
        const lclDouble *Y = VALUE_CAST(lclDouble, start->item(1));
        startPnt.y = Y->value();
    }
    if (start->item(1)->type() == LCLTYPE::INT)
    {
        const lclInteger *Y = VALUE_CAST(lclInteger, start->item(1));
        startPnt.y = double(Y->value());
    }

    if (start->count() == 3)
    {
        if (start->item(2)->type() == LCLTYPE::REAL)
        {
            const lclDouble *Z = VALUE_CAST(lclDouble, start->item(2));
            startPnt.z = Z->value();
        }
        if (start->item(2)->type() == LCLTYPE::INT)
        {
            const lclInteger *Z = VALUE_CAST(lclInteger, start->item(2));
            startPnt.z = double(Z->value());
        }
    }

    if (end->count() < 2)
    {
        return lcl::nilValue();
    }

    if (end->item(0)->type() == LCLTYPE::REAL)
    {
        const lclDouble *X = VALUE_CAST(lclDouble, end->item(0));
        endPnt.x = X->value();
    }
    if (end->item(0)->type() == LCLTYPE::INT)
    {
        const lclInteger *X = VALUE_CAST(lclInteger, end->item(0));
        endPnt.x = double(X->value());
    }
    if (end->item(1)->type() == LCLTYPE::REAL)
    {
        const lclDouble *Y = VALUE_CAST(lclDouble, end->item(1));
        endPnt.y = Y->value();
    }
    if (end->item(1)->type() == LCLTYPE::INT)
    {
        const lclInteger *Y = VALUE_CAST(lclInteger, end->item(1));
        endPnt.y = double(Y->value());
    }

    if (end->count() == 3)
    {
        if (end->item(2)->type() == LCLTYPE::REAL)
        {
            const lclDouble *Z = VALUE_CAST(lclDouble, end->item(2));
            endPnt.z = Z->value();
        }
        if (end->item(2)->type() == LCLTYPE::INT)
        {
            const lclInteger *Z = VALUE_CAST(lclInteger, end->item(2));
            endPnt.z = double(Z->value());
        }
    }

    RS_SCRIPTINGAPI->grdraw(startPnt, endPnt, color->value(), highlight);

    return lcl::nilValue();
}

BUILTIN("grtext")
{
    CHECK_ARGS_IS(2);
    ARG(lclInteger, flag);
    ARG(lclString, msg);

    if (msg->value() != ""
            && RS_SCRIPTINGAPI->grtext(flag->value(), msg->value().c_str()))
    {
        return lcl::string(msg->value());
    }

    return lcl::nilValue();
}

BUILTIN("grvecs")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    ARG(lclSequence, vlist);
    if (args == 2) {
        ARG(lclSequence, trans);
        Q_UNUSED(trans)
    }

    int count = vlist->count();
    if (count < 2) {
        return lcl::nilValue();
    }

    std::vector<grdraw_line_t> lines;
    int currentColor = 7;

    for (int i = 0; i < count; ) {
        if (vlist->item(i)->type() == LCLTYPE::INT) {
            currentColor = VALUE_CAST(lclInteger, vlist->item(i))->value();
            i++;
        }
        if (i + 1 >= count) {
            break;
        }
        const lclSequence* start = VALUE_CAST(lclSequence, vlist->item(i++));
        const lclSequence* end   = VALUE_CAST(lclSequence, vlist->item(i++));

        grdraw_line_t line;
        line.color = currentColor;
        if (!extractPoint(start, line.start) || !extractPoint(end, line.end)) {
            return lcl::nilValue();
        }
        lines.push_back(line);
    }

    if (!lines.empty()) {
        RS_SCRIPTINGAPI->grvecs(lines);
    }
    return lcl::nilValue();
}

BUILTIN("hash-map")
{
    Q_UNUSED(name);
    return lcl::hash(argsBegin, argsEnd, true);
}

BUILTIN("help")
{
    int args = CHECK_ARGS_BETWEEN(0, 1);

    if (args == 1)
    {
        ARG(lclString, str);
        RS_SCRIPTINGAPI->help(str->value().c_str());
        return lcl::nilValue();
    }

    RS_SCRIPTINGAPI->help();
    return lcl::nilValue();
}

BUILTIN("initget") {
    int args = CHECK_ARGS_BETWEEN(1, 2);
    int bit = 0;

    if (args == 2)
    {
        AG_INT(b);
        bit = b->value();
    }
    ARG(lclString, str);
    RS_SCRIPTINGAPI->initGet(bit, str->value().c_str());

    return lcl::nilValue();
}

BUILTIN("keys")
{
    CHECK_ARGS_IS(1);
    ARG(lclHash, hash);
    return hash->keys();
}

BUILTIN("keyword")
{
    CHECK_ARGS_IS(1);
    const lclValuePtr arg = *argsBegin++;
    if (lclKeyword* s = DYNAMIC_CAST(lclKeyword, arg))
      return s;
    if (const lclString* s = DYNAMIC_CAST(lclString, arg))
      return lcl::keyword(":" + s->value());
    LCL_FAIL("keyword expects a keyword or string");
    return lcl::nilValue();
}

BUILTIN("last")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, seq);

    LCL_CHECK(0 < seq->count(), "Index out of range");
    return seq->item(seq->count()-1);
}

BUILTIN("license")
{
    CHECK_ARGS_IS(0);
    QFile f(":/gpl-2.0.txt");
    if (!f.open(QFile::ReadOnly | QFile::Text))
    {
        return lcl::nilValue();
    }
    QTextStream in(&f);
    std::cout << in.readAll().toStdString();

    return lcl::nilValue();
}

BUILTIN("list")
{
    Q_UNUSED(name);
    return lcl::list(argsBegin, argsEnd);
}

BUILTIN("listp")
{
    CHECK_ARGS_IS(1);
    return (DYNAMIC_CAST(lclList, *argsBegin)) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("load_dialog") {
    CHECK_ARGS_IS(1);
    ARG(lclString, path);

    return lcl::integer(RS_SCRIPTINGAPI->loadDialog(path->value().c_str()));
}

BUILTIN("log")
{
    BUILTIN_FUNCTION(log);
}

BUILTIN("logand")
{
    int argCount = CHECK_ARGS_AT_LEAST(0);
    int result = 0;
    [[maybe_unused]] double floatValue = 0;
    [[maybe_unused]] int intValue = 0;

    if (argCount == 0) {
        return lcl::integer(0);
    }
    else {
        CHECK_IS_NUMBER(argsBegin->ptr());
        if (INT_PTR) {
            ADD_INT_VAL(*intVal);
            intValue = intVal->value();
            if (argCount == 1) {
                return lcl::integer(intValue);
            }
            else {
                result = intValue;
            }
        }
        else {
            ADD_FLOAT_VAL(*floatVal);
            floatValue = floatVal->value();
            if (argCount == 1) {
                return lcl::integer(int(floatValue));
            }
            else {
                result = int(floatValue);
            }
        }
    }
    for (auto it = argsBegin; it != argsEnd; it++) {
        CHECK_IS_NUMBER(it->ptr());
        if (it->ptr()->type() == LCLTYPE::INT) {
            const lclInteger* i = VALUE_CAST(lclInteger, *it);
            result = result & i->value();
        }
        else {
            const lclDouble* i = VALUE_CAST(lclDouble, *it);
            result = result & int(i->value());
        }
    }
    return lcl::integer(result);
}

BUILTIN("log10")
{
    CHECK_ARGS_IS(1);
    if (FLOAT_PTR) {
        ADD_FLOAT_VAL(*lhs)
        if (lhs->value() < 0) {
            return lcl::nilValue();
        }
        return lcl::ldouble(log10(lhs->value())); }
    else {
        ADD_INT_VAL(*lhs)
        if (lhs->value() < 0) {
            return lcl::nilValue();
        }
        return lcl::ldouble(log10(lhs->value())); }
}

BUILTIN("macro?")
{
    CHECK_ARGS_IS(1);

    // Macros are implemented as lambdas, with a special flag.
    const lclLambda* lambda = DYNAMIC_CAST(lclLambda, *argsBegin);
    return lcl::boolean((lambda != NULL) && lambda->isMacro());
}

BUILTIN("map")
{
    CHECK_ARGS_IS(2);
    lclValuePtr op = *argsBegin++; // this gets checked in APPLY
    ARG(lclSequence, source);

    const int length = source->count();
    lclValueVec* items = new lclValueVec(length);
    auto it = source->begin();
    for (int i = 0; i < length; i++) {
      items->at(i) = APPLY(op, it+i, it+i+1);
    }

    return  lcl::list(items);
}

BUILTIN("mapcar")
{
    int argCount = CHECK_ARGS_AT_LEAST(2);
    lclValuePtr op = *argsBegin++;
    if (op->type() == LCLTYPE::SYM || op->type() == LCLTYPE::LIST) {
        op = EVAL(op, nullptr);
    }

    std::vector<const lclSequence*> seqs;
    seqs.reserve(argCount - 1);
    int minLen = INT_MAX;

    for (auto it = argsBegin; it != argsEnd; ++it) {
        if (*it == lcl::nilValue()) {
            return lcl::nilValue();
        }
        const lclSequence* seq = VALUE_CAST(lclSequence, *it);
        seqs.push_back(seq);
        minLen = std::min(minLen, seq->count());
    }

    if (minLen == 0 || minLen == INT_MAX) {
        return lcl::nilValue();
    }

    lclValueVec* result = new lclValueVec();
    result->reserve(minLen);
    lclValueVec callArgs(seqs.size());

    for (int i = 0; i < minLen; ++i) {
        for (size_t s = 0; s < seqs.size(); ++s) {
            callArgs[s] = seqs[s]->item(i);
        }
        result->push_back(APPLY(op, callArgs.begin(), callArgs.end()));
    }
    return lcl::list(result);
}


BUILTIN("max")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    bool hasFloat = ARGS_HAS_FLOAT;
    bool unset = true;
    [[maybe_unused]] double floatValue = 0;
    [[maybe_unused]] int intValue = 0;

    if (count == 1)
    {
        if (hasFloat) {
            ADD_FLOAT_VAL(*floatVal);
            floatValue = floatVal->value();
            return lcl::ldouble(floatValue);
        }
        else {
            ADD_INT_VAL(*intVal);
            intValue = intVal->value();
            return lcl::integer(intValue);
        }
    }

    if (hasFloat) {
        do {
            if (FLOAT_PTR) {
                if (unset) {
                    unset = false;
                    ADD_FLOAT_VAL(*floatVal);
                    floatValue = floatVal->value();
                }
                else {
                    ADD_FLOAT_VAL(*floatVal)
                    if (floatVal->value() > floatValue) {
                        floatValue = floatVal->value();
                    }
                }
            }
            else {
                if (unset) {
                    unset = false;
                    ADD_INT_VAL(*intVal);
                    floatValue = double(intVal->value());
                }
                else {
                    ADD_INT_VAL(*intVal);
                    if (intVal->value() > floatValue)
                    {
                        floatValue = double(intVal->value());
                    }
                }
            }
            argsBegin++;
        } while (argsBegin != argsEnd);
        return lcl::ldouble(floatValue);
    } else {
        ADD_INT_VAL(*intVal);
        intValue = intVal->value();
        argsBegin++;
        do {
            ADD_INT_VAL(*intVal);
            if (intVal->value() > intValue)
            {
                intValue = intVal->value();
            }
            argsBegin++;
        } while (argsBegin != argsEnd);
        return lcl::integer(intValue);
    }
}

BUILTIN("member?")
{
    CHECK_ARGS_IS(2);
    lclValuePtr op = *argsBegin++;
    if (*argsBegin == lcl::nilValue()) {
        return lcl::nilValue();
    }
    ARG(lclSequence, seq);

    String target = op->print(true);
    for (int i = 0; i < seq->count(); i++) {
        if (seq->item(i)->print(true) == target) {
            return lcl::trueValue();
        }
    }
    return lcl::nilValue();
}

BUILTIN("meta")
{
    CHECK_ARGS_IS(1);
    lclValuePtr obj = *argsBegin++;

    return obj->meta();
}

BUILTIN("min")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    bool hasFloat = ARGS_HAS_FLOAT;
    bool unset = true;
    [[maybe_unused]] double floatValue = 0;
    [[maybe_unused]] int intValue = 0;

    if (count == 1)
    {
        if (hasFloat) {
            ADD_FLOAT_VAL(*floatVal);
            floatValue = floatVal->value();
            return lcl::ldouble(floatValue);
        }
        else {
            ADD_INT_VAL(*intVal);
            intValue = intVal->value();
            return lcl::integer(intValue);
        }
    }

    if (hasFloat) {
        do {
            if (FLOAT_PTR) {
                if (unset) {
                    unset = false;
                    ADD_FLOAT_VAL(*floatVal);
                    floatValue = floatVal->value();
                }
                else {
                    ADD_FLOAT_VAL(*floatVal)
                    if (floatVal->value() < floatValue) {
                        floatValue = floatVal->value();
                    }
                }
            }
            else {
                if (unset) {
                    unset = false;
                    ADD_INT_VAL(*intVal);
                    floatValue = double(intVal->value());
                }
                else {
                    ADD_INT_VAL(*intVal);
                    if (intVal->value() < floatValue) {
                        floatValue = double(intVal->value());
                    }
                }
            }
            argsBegin++;
        } while (argsBegin != argsEnd);
        return lcl::ldouble(floatValue);
    } else {
        ADD_INT_VAL(*intVal);
        intValue = intVal->value();
        argsBegin++;
        do {
            ADD_INT_VAL(*intVal);
            if (intVal->value() < intValue) {
                intValue = intVal->value();
            }
            argsBegin++;
        } while (argsBegin != argsEnd);
        return lcl::integer(intValue);
    }
}

BUILTIN("minus?")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::REAL)
    {
        lclDouble* val = VALUE_CAST(lclDouble, EVAL(*argsBegin, NULL));
        return lcl::boolean(val->value() < 0.0);

    }
    else if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::INT)
    {
        lclInteger* val = VALUE_CAST(lclInteger, EVAL(*argsBegin, NULL));
        return lcl::boolean(val->value() < 0);
    }
    return lcl::falseValue();
}

BUILTIN("minusp")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::REAL)
    {
        lclDouble* val = VALUE_CAST(lclDouble, EVAL(*argsBegin, NULL));
        return val->value() < 0 ? lcl::trueValue() : lcl::nilValue();
    }
    else if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::INT)
    {
        lclInteger* val = VALUE_CAST(lclInteger, EVAL(*argsBegin, NULL));
        return val->value() < 0 ? lcl::trueValue() : lcl::nilValue();
    }
    return lcl::nilValue();
}

BUILTIN("mode_tile")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, key);
    AG_INT(mode);

    return RS_SCRIPTINGAPI->modeTile(key->value().c_str(),
                                     mode->value()) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("new_dialog")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, dlgName);
    AG_INT(id);

    return RS_SCRIPTINGAPI->newDialog(dlgName->value().c_str(),
                                      id->value()) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("nth")
{
    // twisted parameter for both LISPs!
    CHECK_ARGS_IS(2);
    int n;

    if(INT_PTR)
    {
        AG_INT(index);
        ARG(lclSequence, seq);
        n = index->value();
        LCL_CHECK(n >= 0 && n < seq->count(), "Index out of range");
        return seq->item(n);
    }
    else if(FLOAT_PTR) {
        // add dummy for error msg
        AG_INT(index);
        [[maybe_unused]] const String dummy = index->print(true);
        return lcl::nilValue();
    }
    else {
        ARG(lclSequence, seq);
        AG_INT(index);
        n = index->value();
        LCL_CHECK(n >= 0 && n < seq->count(), "Index out of range");
        return seq->item(n);
    }
}

BUILTIN("null")
{
    CHECK_ARGS_IS(1);
    if (NIL_PTR) {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("number?")
{
    CHECK_ARGS_IS(1);
    return lcl::boolean(DYNAMIC_CAST(lclInteger, *argsBegin) ||
            DYNAMIC_CAST(lclDouble, *argsBegin));
}

BUILTIN("numberp")
{
    CHECK_ARGS_IS(1);
    return (DYNAMIC_CAST(lclInteger, *argsBegin) ||
            DYNAMIC_CAST(lclDouble, *argsBegin)) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("open")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, filename);
    ARG(lclString, m);
    const char mode = std::tolower(m->value().c_str()[0]);
    lclFile* pf = new lclFile(filename->value().c_str(), mode);

    return pf->open();
}

BUILTIN("pix_image")
{
    CHECK_ARGS_IS(5);
    AG_INT(x);
    AG_INT(y);
    AG_INT(width);
    AG_INT(height);
    ARG(lclString, path);

    return RS_SCRIPTINGAPI->pixImage(x->value(),
                                     y->value(),
                                     width->value(),
                                     height->value(),
                                     path->value().c_str()) ? lcl::string(path->value()) : lcl::nilValue();
}

BUILTIN("polar")
{
    CHECK_ARGS_IS(3);
    double angle, dist, x, y, z;
    ARG(lclSequence, seq);

    CHECK_IS_NUMBER(seq->item(0))
    CHECK_IS_NUMBER(seq->item(1))

    if (FLOAT_PTR) {
        ADD_FLOAT_VAL(*floatAngle)
        angle = floatAngle->value();
    }
    else
    {
        ADD_INT_VAL(*intAngle)
        angle = double(intAngle->value());
    }
    argsBegin++;
    if (FLOAT_PTR) {
        ADD_FLOAT_VAL(*floatDist)
        dist = floatDist->value();
    }
    else
    {
        ADD_INT_VAL(*intDist)
        dist = double(intDist->value());
    }

    if(seq->count() == 2)
    {
        if (seq->item(0)->type() == LCLTYPE::INT)
        {
            const lclInteger* intX = VALUE_CAST(lclInteger, seq->item(0));
            x = double(intX->value());
        }
        else
        {
            const lclDouble* floatX = VALUE_CAST(lclDouble, seq->item(0));
            x = floatX->value();
        }

        if (seq->item(1)->type() == LCLTYPE::INT)
        {
            const lclInteger* intY = VALUE_CAST(lclInteger, seq->item(1));
            y = double(intY->value());
        }
        else
        {
            const lclDouble* floatY = VALUE_CAST(lclDouble, seq->item(1));
            y = floatY->value();
        }

        lclValueVec* items = new lclValueVec(2);
        items->at(0) = lcl::ldouble(x + dist * std::sin(angle));
        items->at(1) = lcl::ldouble(y + dist * std::cos(angle));
        return lcl::list(items);
    }

    if(seq->count() == 3)
    {
        CHECK_IS_NUMBER(seq->item(2))

        if (seq->item(0)->type() == LCLTYPE::INT)
        {
            const lclInteger* intX = VALUE_CAST(lclInteger, seq->item(0));
            x = double(intX->value());
        }
        else
        {
            const lclDouble* floatX = VALUE_CAST(lclDouble, seq->item(0));
            x = floatX->value();
        }

        if (seq->item(1)->type() == LCLTYPE::INT)
        {
            const lclInteger* intY = VALUE_CAST(lclInteger, seq->item(1));
            y = double(intY->value());
        }
        else
        {
            const lclDouble* floatY = VALUE_CAST(lclDouble, seq->item(1));
            y = floatY->value();
        }

        if (seq->item(2)->type() == LCLTYPE::INT)
        {
            const lclInteger* intY = VALUE_CAST(lclInteger, seq->item(2));
            z = double(intY->value());
        }
        else
        {
            const lclDouble* floatY = VALUE_CAST(lclDouble, seq->item(2));
            z = floatY->value();
        }
        lclValueVec* items = new lclValueVec(3);
        items->at(0) = lcl::ldouble(x + dist * std::sin(angle));
        items->at(1) = lcl::ldouble(y + dist * std::cos(angle));
        items->at(2) = lcl::ldouble(z);
        return lcl::list(items);
    }
    return lcl::nilValue();
}

BUILTIN("pr-str")
{
    Q_UNUSED(name);
    return lcl::string(printValues(argsBegin, argsEnd, " ", true));
}

BUILTIN("prin1")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    if (args == 0) {
        std::cout << std::endl;
        return lcl::nullValue();
    }
    lclFile* pf = NULL;
    LCLTYPE type = argsBegin->ptr()->type();
    String boolean = argsBegin->ptr()->print(true);
    lclValueIter value = argsBegin;

    if (args == 2) {
        argsBegin++;
        if (argsBegin->ptr()->print(true) != "nil") {
            pf = VALUE_CAST(lclFile, *argsBegin);
        }
    }
    if (boolean == "nil") {
        if (pf) {
            pf->writeLine("\"nil\"");
        }
        else {
            std::cout << "\"nil\"";
        }
            return lcl::nilValue();
    }
    if (boolean == "false") {
        if (pf) {
            pf->writeLine("\"false\"");
        }
        else {
            std::cout << "\"false\"";
        }
            return lcl::falseValue();
    }
    if (boolean == "true") {
        if (pf) {
            pf->writeLine("\"true\"");
        }
        else {
            std::cout << "\"true\"";
        }
            return lcl::trueValue();
    }
    if (boolean == "T") {
        if (pf) {
            pf->writeLine("\"T\"");
        }
        else {
            std::cout << "\"T\"";
        }
            return lcl::trueValue();
    }

    switch(type) {
        case LCLTYPE::FILE: {
            lclFile* f = VALUE_CAST(lclFile, *value);
            char filePtr[32];
            //sprintf(filePtr, "%p", f->value());
            snprintf(filePtr, 32, "%p", f->value());
            const String file = filePtr;
            if (pf) {
                pf->writeLine("\"" + file + "\"");
            }
            else {
                std::cout << "\"" << file << "\"";
            }
            return f;
        }
        case LCLTYPE::INT: {
            lclInteger* i = VALUE_CAST(lclInteger, *value);
            if (pf) {
                pf->writeLine("\"" + i->print(true) + "\"");
            }
            else {
                std::cout << "\"" << i->print(true) << "\"";
            }
            return i;
        }
        case LCLTYPE::LIST: {
            lclList* list = VALUE_CAST(lclList, *value);
            if (pf) {
                pf->writeLine("\"" + list->print(true) + "\"");
            }
            else {
                std::cout << "\"" << list->print(true) << "\"";
            }
            return list;
        }
        case LCLTYPE::MAP: {
            lclHash* hash = VALUE_CAST(lclHash, *value);
            if (pf) {
                pf->writeLine("\"" + hash->print(true) + "\"");
            }
            else {
                std::cout << "\"" << hash->print(true) << "\"";
            }
            return hash;
         }
        case LCLTYPE::REAL: {
            lclDouble* d = VALUE_CAST(lclDouble, *value);
            if (pf) {
                pf->writeLine("\"" + d->print(true) + "\"");
            }
            else {
                std::cout << "\"" << d->print(true) << "\"";
            }
            return d;
        }
        case LCLTYPE::STR: {
            lclString* str = VALUE_CAST(lclString, *value);
            if (pf) {
                pf->writeLine("\"" + str->value() + "\"");
            }
            else {
                std::cout << "\"" << str->value() << "\"";
            }
            return str;
        }
        case LCLTYPE::SYM: {
            lclSymbol* sym = VALUE_CAST(lclSymbol, *value);
            if (pf) {
                pf->writeLine("\"" + sym->value() + "\"");
            }
            else {
                std::cout << "\"" << sym->value() << "\"";
            }
            return sym;
        }
        case LCLTYPE::VEC: {
            lclVector* vector = VALUE_CAST(lclVector, *value);
            if (pf) {
                pf->writeLine("\"" + vector->print(true) + "\"");
            }
            else {
                std::cout << "\"" << vector->print(true) << "\"";
            }
            return vector;
        }
        case LCLTYPE::KEYW: {
            lclKeyword* keyword = VALUE_CAST(lclKeyword, *value);
            if (pf) {
                pf->writeLine("\"" + keyword->print(true) + "\"");
            }
            else {
                std::cout << "\"" << keyword->print(true) << "\"";
            }
            return keyword;
        }
        default: {
            if (pf) {
                pf->writeLine("\"nil\"");
            }
            else {
                std::cout << "\"nil\"";
            }
            return lcl::nilValue();
        }
    }

    if (pf) {
        pf->writeLine("\"nil\"");
    }
    else {
        std::cout << "\"nil\"";
    }
        return lcl::nilValue();
}

BUILTIN("princ")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    if (args == 0) {
        std::cout << std::endl;
        fflush(stdout);
        return lcl::nullValue();
    }
    lclFile* pf = NULL;
    LCLTYPE type = argsBegin->ptr()->type();
    String boolean = argsBegin->ptr()->print(true);
    lclValueIter value = argsBegin;

    if (args == 2) {
        argsBegin++;
        if (argsBegin->ptr()->print(true) != "nil") {
            pf = VALUE_CAST(lclFile, *argsBegin);
        }
    }
    if (boolean == "nil") {
        if (pf) {
            pf->writeLine("nil");
        }
        else {
            std::cout << "nil";
        }
            return lcl::nilValue();
    }
    if (boolean == "false") {
        if (pf) {
            pf->writeLine("false");
        }
        else {
            std::cout << "false";
        }
            return lcl::falseValue();
    }
    if (boolean == "true") {
        if (pf) {
            pf->writeLine("true");
        }
        else {
            std::cout << "true";
        }
            return lcl::trueValue();
    }
    if (boolean == "T") {
        if (pf) {
            pf->writeLine("T");
        }
        else {
            std::cout << "T";
        }
            return lcl::trueValue();
    }

    switch(type) {
        case LCLTYPE::FILE: {
            lclFile* f = VALUE_CAST(lclFile, *value);
            char filePtr[32];
            //sprintf(filePtr, "%p", f->value());
            snprintf(filePtr, 32, "%p", f->value());
            const String file = filePtr;
            if (pf) {
                pf->writeLine(file);
            }
            else {
                std::cout << file;
            }
            return f;
        }
        case LCLTYPE::INT: {
            lclInteger* i = VALUE_CAST(lclInteger, *value);
            if (pf) {
                pf->writeLine(i->print(true));
            }
            else {
                std::cout << i->print(true);
            }
            return i;
        }
        case LCLTYPE::LIST: {
            lclList* list = VALUE_CAST(lclList, *value);
            if (pf) {
                pf->writeLine(list->print(true));
            }
            else {
                std::cout << list->print(true);
            }
            return list;
        }
        case LCLTYPE::MAP: {
            lclHash* hash = VALUE_CAST(lclHash, *value);
            if (pf) {
                pf->writeLine(hash->print(true));
            }
            else {
                std::cout << hash->print(true);
            }
            return hash;
         }
        case LCLTYPE::REAL: {
            lclDouble* d = VALUE_CAST(lclDouble, *value);
            if (pf) {
                pf->writeLine(d->print(true));
            }
            else {
                std::cout << d->print(true);
            }
            return d;
        }
        case LCLTYPE::STR: {
            lclString* str = VALUE_CAST(lclString, *value);
            if (pf) {
                pf->writeLine(str->value());
            }
            else {
                std::cout << str->value();
                fflush(stdout);
            }
            return str;
        }
        case LCLTYPE::SYM: {
            lclSymbol* sym = VALUE_CAST(lclSymbol, *value);
            if (pf) {
                pf->writeLine(sym->value());
            }
            else {
                std::cout << sym->value();
            }
            return sym;
        }
        case LCLTYPE::VEC: {
            lclVector* vector = VALUE_CAST(lclVector, *value);
            if (pf) {
                pf->writeLine(vector->print(true));
            }
            else {
                std::cout << vector->print(true);
            }
            return vector;
        }
        case LCLTYPE::KEYW: {
            lclKeyword* keyword = VALUE_CAST(lclKeyword, *value);
            if (pf) {
                pf->writeLine(keyword->print(true));
            }
            else {
                std::cout << keyword->print(true);
            }
            return keyword;
        }
        default: {
            if (pf) {
                pf->writeLine("nil");
            }
            else {
                std::cout << "nil";
            }
            return lcl::nilValue();
        }
        fflush(stdout);
    }

    if (pf) {
        pf->writeLine("nil");
    }
    else {
        std::cout << "nil";
    }
        return lcl::nilValue();
}

BUILTIN("print")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);
    if (args == 0) {
        std::cout << std::endl;
        return lcl::nullValue();
    }
    lclFile* pf = NULL;
    LCLTYPE type = argsBegin->ptr()->type();
    String boolean = argsBegin->ptr()->print(true);
    lclValueIter value = argsBegin;

    if (args == 2) {
        argsBegin++;
        if (argsBegin->ptr()->print(true) != "nil") {
            pf = VALUE_CAST(lclFile, *argsBegin);
        }
    }
    if (boolean == "nil") {
        if (pf) {
            pf->writeLine("\n\"nil\" ");
        }
        else {
            std::cout << "\n\"nil\" ";
        }
            return lcl::nilValue();
    }
    if (boolean == "false") {
        if (pf) {
            pf->writeLine("\n\"false\" ");
        }
        else {
            std::cout << "\n\"false\" ";
        }
            return lcl::falseValue();
    }
    if (boolean == "true") {
        if (pf) {
            pf->writeLine("\n\"true\" ");
        }
        else {
            std::cout << "\n\"true\" ";
        }
            return lcl::trueValue();
    }
    if (boolean == "T") {
        if (pf) {
            pf->writeLine("\n\"T\" ");
        }
        else {
            std::cout << "\n\"T\" ";
        }
            return lcl::trueValue();
    }

    switch(type) {
        case LCLTYPE::FILE: {
            lclFile* f = VALUE_CAST(lclFile, *value);
            char filePtr[32];
            //sprintf(filePtr, "%p", f->value());
            snprintf(filePtr, 32, "%p", f->value());
            const String file = filePtr;
            if (pf) {
                pf->writeLine("\n\"" + file + "\" ");
            }
            else {
                std::cout << "\n\"" << file << "\" ";
            }
            return f;
        }
        case LCLTYPE::INT: {
            lclInteger* i = VALUE_CAST(lclInteger, *value);
            if (pf) {
                pf->writeLine("\n\"" + i->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << i->print(true) << "\" ";
            }
            return i;
        }
        case LCLTYPE::LIST: {
            lclList* list = VALUE_CAST(lclList, *value);
            if (pf) {
                pf->writeLine("\n\"" + list->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << list->print(true) << "\" ";
            }
            return list;
        }
        case LCLTYPE::MAP: {
            lclHash* hash = VALUE_CAST(lclHash, *value);
            if (pf) {
                pf->writeLine("\n\"" + hash->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << hash->print(true) << "\" ";
            }
            return hash;
         }
        case LCLTYPE::REAL: {
            lclDouble* d = VALUE_CAST(lclDouble, *value);
            if (pf) {
                pf->writeLine("\n\"" + d->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << d->print(true) << "\" ";
            }
            return d;
        }
        case LCLTYPE::STR: {
            lclString* str = VALUE_CAST(lclString, *value);
            if (pf) {
                pf->writeLine("\n\"" + str->value() + "\" ");
            }
            else {
                std::cout << "\n\"" << str->value() << "\" ";
            }
            return str;
        }
        case LCLTYPE::SYM: {
            lclSymbol* sym = VALUE_CAST(lclSymbol, *value);
            if (pf) {
                pf->writeLine("\n\"" + sym->value() + "\" ");
            }
            else {
                std::cout << "\n\"" << sym->value() << "\" ";
            }
            return sym;
        }
        case LCLTYPE::VEC: {
            lclVector* vector = VALUE_CAST(lclVector, *value);
            if (pf) {
                pf->writeLine("\n\"" + vector->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << vector->print(true) << "\" ";
            }
            return vector;
        }
        case LCLTYPE::KEYW: {
            lclKeyword* keyword = VALUE_CAST(lclKeyword, *value);
            if (pf) {
                pf->writeLine("\n\"" + keyword->print(true) + "\" ");
            }
            else {
                std::cout << "\n\"" << keyword->print(true) << "\" ";
            }
            return keyword;
        }
        default: {
            if (pf) {
                pf->writeLine("\n\"nil\" ");
            }
            else {
                std::cout << "\n\"nil\" ";
            }
            return lcl::nilValue();
        }
    }

    if (pf) {
        pf->writeLine("\n\"nil\" ");
    }
    else {
        std::cout << "\n\"nil\" ";
    }
        return lcl::nilValue();
}

BUILTIN("println")
{
    Q_UNUSED(name);
    std::cout << printValues(argsBegin, argsEnd, " ", false) << std::endl;
    return lcl::nilValue();
}

BUILTIN("prn")
{
    Q_UNUSED(name);
    std::cout << printValues(argsBegin, argsEnd, " ", true) << std::endl;
    return lcl::nilValue();
}

BUILTIN("prompt")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);

    RS_SCRIPTINGAPI->prompt(Lisp_CommandEdit, str->value().c_str());

    return lcl::nilValue();
}

BUILTIN("py-eval-float")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, com);
    double result;
    QString error;
    int err = RS_PYTHON->evalFloat(com->value().c_str(), result, error);
    if (err == 0)
    {
        return lcl::ldouble(result);
    }
    std::cout << error.toStdString() << std::endl;
    LCL_FAIL("'py-eval-float' exec python failed");
    return lcl::nilValue();
}

BUILTIN("py-eval-integer")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, com);
    int result;
    QString error;
    int err = RS_PYTHON->evalInteger(com->value().c_str(), result, error);
    if (err == 0)
    {
        return lcl::integer(result);
    }
    std::cout << error.toStdString() << std::endl;
    LCL_FAIL("'py-eval-integer' exec python failed");
     return lcl::nilValue();
}

BUILTIN("py-eval-string")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, com);
    QString result;
    QString error;
    int err = RS_PYTHON->evalString(com->value().c_str(), result, error);
    if (err == 0)
    {
        return lcl::string(result.toStdString());
    }
    std::cout << error.toStdString() << std::endl;
    LCL_FAIL("'py-eval-string' exec python failed");
    return lcl::nilValue();
}

BUILTIN("py-eval-value")
{
    CHECK_ARGS_IS(1);
    bool is_map = false;
    ARG(lclString, com);
    QString result;
    QString error;
    std::string command = "print(";
    command += com->value();
    command += ")";
    int err = RS_PYTHON->evalString(command.c_str(), result, error);

    if (err == 0)
    {
        for (auto i = result.size()-1; i > 0; --i)
        {
            if (result.at(i) == ':')
            {
                is_map = true;
                result.remove(i-1, 2);
                continue;
            }

            if (is_map && result.at(i) == '\'')
            {
                is_map = false;
                result.replace(i, 1, ":");
            }
        }

        static const QRegularExpression dq = QRegularExpression(QStringLiteral("[\"]"));
        static const QRegularExpression q = QRegularExpression(QStringLiteral("[']"));
        static const QRegularExpression rb = QRegularExpression(QStringLiteral("[(]"));
        result.remove(',');
        result.replace(dq, "\\\"");
        result.replace(q, "\"");
        result.replace(rb, "'(");
        return EVAL(readStr(result.toStdString()), NULL);
    }
    std::cout << error.toStdString();
    LCL_FAIL("'py-eval-value' exec python failed");
    return lcl::nilValue();
}

BUILTIN("py-simple-string")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, com);
    return lcl::integer(RS_PYTHON->runString(com->value().c_str()));
}

BUILTIN("py-simple-file")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, com);
    return lcl::integer(RS_PYTHON->runFile(com->value().c_str()));
}

BUILTIN("rand")
{
    CHECK_ARGS_IS(0);
    std::random_device rd;  // Will be used to obtain a seed for the random number engine
    std::mt19937 gen(rd()); // Standard mersenne_twister_engine seeded with rd()
    std::uniform_real_distribution<> dis(0.0, 1.0);

    return lcl::ldouble(dis(gen));
}

BUILTIN("rand-int")
{
    CHECK_ARGS_IS(1);
    AG_INT(max);
    return lcl::integer(rand() % max->value());
}

BUILTIN("read-string")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);

    return readStr(str->value());
}

BUILTIN("read-line")
{
    if (!CHECK_ARGS_AT_LEAST(0))
    {
        QString s;
        bool fallback = true;
        if (fallback)
        {
            s = RS_SCRIPTINGAPI->getStrDlg("Enter a text:").c_str();

            return lcl::string(s.toStdString());
        }
        else
        {
            //line = Lisp_CommandEdit->getline(str->value().c_str());
            return lcl::string(s.toStdString());
        }
    }
    ARG(lclFile, pf);

    return pf->readLine();
}

BUILTIN("read-char")
{
    if (!CHECK_ARGS_AT_LEAST(0))
    {
        return lcl::integer(int(RS_SCRIPTINGAPI->readChar()));
    }
    ARG(lclFile, pf);

    return pf->readChar();
}
#if 0
BUILTIN("readline")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);

    return readline(str->value());
}
#endif
BUILTIN("rem")
{
    CHECK_ARGS_AT_LEAST(2);
    if (ARGS_HAS_FLOAT) {
        [[maybe_unused]] double floatValue = 0;
        if (FLOAT_PTR) {
            ADD_FLOAT_VAL(*floatVal)
            floatValue = floatValue + floatVal->value();
            LCL_CHECK(floatVal->value() != 0.0, "Division by zero");
    }
    else {
        ADD_INT_VAL(*intVal)
        floatValue = floatValue + double(intVal->value());
        LCL_CHECK(intVal->value() != 0, "Division by zero");
    }
    argsBegin++;
    do {
        if (FLOAT_PTR) {
            ADD_FLOAT_VAL(*floatVal)
            floatValue = fmod(floatValue, floatVal->value());
            LCL_CHECK(floatVal->value() != 0.0, "Division by zero");
        }
        else {
            ADD_INT_VAL(*intVal)
            floatValue = fmod(floatValue, double(intVal->value()));
            LCL_CHECK(intVal->value() != 0, "Division by zero");
        }
        argsBegin++;
    } while (argsBegin != argsEnd);
    return lcl::ldouble(floatValue);
    } else {
        [[maybe_unused]] int intValue = 0;
        ADD_INT_VAL(*intVal) // +
        intValue = intValue + intVal->value();
        LCL_CHECK(intVal->value() != 0, "Division by zero");
        argsBegin++;
        do {
            ADD_INT_VAL(*intVal)
            intValue = int(fmod(double(intValue), double(intVal->value())));
            LCL_CHECK(intVal->value() != 0, "Division by zero");
            argsBegin++;
        } while (argsBegin != argsEnd);
        return lcl::integer(intValue);
    }
}

BUILTIN("reset!")
{
    CHECK_ARGS_IS(2);
    ARG(lclAtom, atom);
    return atom->reset(*argsBegin);
}

BUILTIN("rest")
{
    CHECK_ARGS_IS(1);
    if (*argsBegin == lcl::nilValue()) {
        return lcl::list(new lclValueVec(0));
    }
    ARG(lclSequence, seq);
    return seq->rest();
}

BUILTIN("reverse")
{
    CHECK_ARGS_IS(1);
    if (*argsBegin == lcl::nilValue()) {
        return lcl::list(new lclValueVec(0));
    }
    ARG(lclSequence, seq);
    return seq->reverse(seq->begin(), seq->end());
}

BUILTIN("seq")
{
    CHECK_ARGS_IS(1);
    lclValuePtr arg = *argsBegin++;
    if (arg == lcl::nilValue()) {
        return lcl::nilValue();
    }
    if (const lclSequence* seq = DYNAMIC_CAST(lclSequence, arg)) {
        return seq->isEmpty() ? lcl::nilValue()
                              : lcl::list(seq->begin(), seq->end());
    }
    if (const lclString* strVal = DYNAMIC_CAST(lclString, arg)) {
        const String str = strVal->value();
        int length = str.length();
        if (length == 0)
            return lcl::nilValue();

        lclValueVec* items = new lclValueVec(length);
        for (int i = 0; i < length; i++) {
            (*items)[i] = lcl::string(str.substr(i, 1));
        }
        return lcl::list(items);
    }
    LCL_FAIL("'%s' is not a string or sequence", arg->print(true).c_str());
    return lcl::nilValue();
}

BUILTIN("set_tile")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, key);
    ARG(lclString, val);

    return RS_SCRIPTINGAPI->setTile(key->value().c_str(),
                                    val->value().c_str()) ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("setvar")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, id);

    double v1=0.0, v2=0.0;
    std::string str_value = "";

    if(INT_PTR)
    {
        ARG(lclInteger, num);
        v1 = static_cast<double>(num->value());
    }

    else if (FLOAT_PTR)
    {
        ARG(lclDouble, num);
        v1 = num->value();
    }

    else if (STR_PTR)
    {
        ARG(lclString, str);
        str_value = str->value();
    }

    else if (LIST_PTR)
    {
        ARG(lclSequence, seq);

        if(seq->count() > 1)
        {
            if (seq->item(0)->type() == LCLTYPE::INT)
            {
                const lclInteger* intX = VALUE_CAST(lclInteger, seq->item(0));
                v1 = double(intX->value());
            }
            else
            {
                const lclDouble* floatX = VALUE_CAST(lclDouble, seq->item(0));
                v1 = floatX->value();
            }

            if (seq->item(1)->type() == LCLTYPE::INT)
            {
                const lclInteger* intY = VALUE_CAST(lclInteger, seq->item(1));
                v2 = double(intY->value());
            }
            else
            {
                const lclDouble* floatY = VALUE_CAST(lclDouble, seq->item(1));
                v2 = floatY->value();
            }
        }
        else
        {
            LCL_FAIL("set SYSVAR failed!");
        }
    }

    else
    {
        LCL_FAIL("set SYSVAR failed!");
    }

    if(!RS_SCRIPTINGAPI->setvar(id->value().c_str(), v1, v2, str_value.c_str()))
    {
        LCL_FAIL("set SYSVAR failed!");
    }

    return getvar(id->value());
}

BUILTIN("sin")
{
    BUILTIN_FUNCTION(sin);
}

BUILTIN("slurp")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, filename);

    std::ios_base::openmode openmode =
        std::ios::ate | std::ios::in | std::ios::binary;
    std::ifstream file(filename->value().c_str(), openmode);
    LCL_CHECK(!file.fail(), "Cannot open %s", filename->value().c_str());

    String data;
    data.reserve(file.tellg());
    file.seekg(0, std::ios::beg);
    data.append(std::istreambuf_iterator<char>(file.rdbuf()),
                std::istreambuf_iterator<char>());

    return lcl::string(data);
}

BUILTIN("sqrt")
{
    BUILTIN_FUNCTION(sqrt);
}

BUILTIN("ssadd")
{
    int args = CHECK_ARGS_BETWEEN(0, 2);

    unsigned int id = 0;
    unsigned int ss = 0;
    unsigned int newss;

    if (args == 2)
    {
        ARG(lclEname, en);
        ARG(lclSelectionSet, set);

        id = en->value();
        ss = set->value();
    }

    return RS_SCRIPTINGAPI->ssadd(id, ss, newss)
            ? lcl::selectionset(newss) : lcl::nilValue();
}

BUILTIN("ssdel")
{
    CHECK_ARGS_IS(2);
    ARG(lclEname, en);
    ARG(lclSelectionSet, set);

    return RS_SCRIPTINGAPI->ssdel(en->value(), set->value())
            ? lcl::selectionset(set->value()) : lcl::nilValue();
}

BUILTIN("ssget")
{
    int args = CHECK_ARGS_BETWEEN(0, 3);
    unsigned int id;

    if (args == 0)
    {
        if (RS_SCRIPTINGAPI->getSelection(id))
        {
            return lcl::selectionset(id);
        }
    }

    std::vector<unsigned int> selection_set;

    if (args > 0 && STR_PTR)
    {
        ARG(lclString, sel);
        const QString &selMethod = sel->value().c_str();

        if(selMethod.contains("X", Qt::CaseInsensitive))
        {
            if (args == 1 && !RS_SCRIPTINGAPI->selectAll(selection_set))
            {
                return lcl::nilValue();
            }

            else if (args == 2)
            {
                ARG(lclSequence, seq);
                const int length = seq->count();
                lclValueVec* items = new lclValueVec(length);
                std::copy(seq->begin(), seq->end(), items->begin());

                RS_ScriptingApiData apiData;

                if (!getApiData(items, apiData))
                {
                    return lcl::nilValue();
                }

                if (RS_SCRIPTINGAPI->getSelectionByData(apiData, selection_set))
                {
                    return lcl::selectionset(id);
                }
            }

            else
            {
                return lcl::nilValue();
            }
        }

        if (selMethod.contains(":S", Qt::CaseInsensitive))
        {
            qDebug() << "[getSingleSelection] :S";
            if (!RS_SCRIPTINGAPI->getSingleSelection(selection_set))
            {
                return lcl::nilValue();
            }
        }

        if (selMethod.contains("A", Qt::CaseInsensitive))
        {
            qDebug() << "[selectAll] A";

            if (!selMethod.contains("-A", Qt::CaseInsensitive) && !RS_SCRIPTINGAPI->selectAll(selection_set))
            {
                return lcl::nilValue();
            }
        }

        if (selMethod.contains("L", Qt::CaseInsensitive))
        {
            unsigned int id = RS_SCRIPTINGAPI->entlast();
            if(id > 0 && !selMethod.contains("-L", Qt::CaseInsensitive))
            {
                selection_set.push_back(id);
            }
        }

        if (selMethod.contains("P", Qt::CaseInsensitive))
        {
            unsigned int id = RS_SCRIPTINGAPI->entnext();
            if(id > 0 && !selMethod.contains("-P", Qt::CaseInsensitive))
            {
                selection_set.push_back(id);
            }
        }
    }

    unsigned int length = selection_set.size();

    if (length == 0)
    {
        return lcl::nilValue();
    }

    lclValueVec* items = new lclValueVec(length);
    for (unsigned int i = 0; i < length; i++) {
        (*items)[i] = lcl::integer(selection_set.at(i));
    }

    id = RS_SCRIPTINGAPI->getNewSelectionId();
    shadowEnv->set(RS_SCRIPTINGAPI->getSelectionName(id), lcl::list(items));

    return lcl::selectionset(id);
}

BUILTIN("sslength")
{
    CHECK_ARGS_IS(1);
    ARG(lclSelectionSet, set);

    return lcl::integer(RS_SCRIPTINGAPI->sslength(set->print(true)));
}

BUILTIN("ssname")
{
    CHECK_ARGS_IS(2);
    ARG(lclSelectionSet, set);
    AG_INT(idx);

    unsigned int id;
    return RS_SCRIPTINGAPI->ssname(set->value(), idx->value(), id)
            ? lcl::ename(id) : lcl::nilValue();
}

BUILTIN("start_dialog")
{
    CHECK_ARGS_IS(0);

    int id =  RS_SCRIPTINGAPI->startDialog();
    return id > -1 ? lcl::integer(id) : lcl::nilValue();
}

BUILTIN("start_image")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, key);

    return RS_SCRIPTINGAPI->startImage(key->value().c_str()) ? lcl::string(key->value()) : lcl::nilValue();
}

BUILTIN("start_list")
{
    int args = CHECK_ARGS_BETWEEN(1, 3);
    int index = -1, operation = -1;

    ARG(lclString, key);

    if (args > 2)
    {
        AG_INT(op);
        operation = op->value();
    }
    if (args == 3)
    {
        AG_INT(idx);
        index = idx->value();
    }

    return RS_SCRIPTINGAPI->startList(key->value().c_str(),
                                      operation, index) ? lcl::string(key->value()) : lcl::nilValue();
}

BUILTIN("startapp")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    ARG(lclString, com);
    String command = com->value();

    if (count > 1)
    {
        ARG(lclString, para);
        command += " ";
        command += para->value();
    }

    if (system(command.c_str()))
    {
        return lcl::nilValue();
    }
    return lcl::integer(count);
}

BUILTIN("str")
{
    Q_UNUSED(name);
    return lcl::string(printValues(argsBegin, argsEnd, "", false));
}

BUILTIN("strcase")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    ARG(lclString, str);
    String trans = str->value();

    if (count > 1)
    {
        ARG(lclConstant, boolVal);
        if (boolVal->isTrue())
        {
            std::transform(trans.begin(), trans.end(), trans.begin(),
                   [](unsigned char c){ return std::tolower(c); });
            return lcl::string(trans);
        }
    }

    std::transform(trans.begin(), trans.end(), trans.begin(),
                   [](unsigned char c){ return std::toupper(c); });

    return lcl::string(trans);
}

BUILTIN("strlen")
{
    CHECK_ARGS_IS(0);
    return lcl::integer(countValues(argsBegin, argsEnd));
}

BUILTIN("substr")
{
    int count = CHECK_ARGS_AT_LEAST(2);
    ARG(lclString, s);
    AG_INT(start);
    int startPos = (int)start->value();

    if (s)
    {
        String bla = s->value();
        if (startPos > (int)bla.size()+1) {
            startPos = (int)bla.size()+1;
        }

        if (count > 2)
        {
            AG_INT(size);
            return lcl::string(bla.substr(startPos-1, size->value()));
        }
        else
        {
                return lcl::string(bla.substr(startPos-1, bla.size()));
        }
    }

    return lcl::string(String(""));
}

BUILTIN("subst")
{
    CHECK_ARGS_IS(3);
    lclValuePtr newSym = *argsBegin++;
    lclValuePtr oldSym = *argsBegin++;
    if (*argsBegin == lcl::nilValue()) {
        return lcl::nilValue();
    }
    ARG(lclSequence, seq);

    const int length = seq->count();
    String target = oldSym->print(true);
    lclValueVec* items = new lclValueVec(length);

    for (int i = 0; i < length; i++) {
        if (seq->item(i)->print(true) == target) {
            (*items)[i] = newSym;
        } else {
            (*items)[i] = seq->item(i);
        }
    }
    return lcl::list(items);
}

BUILTIN("swap!")
{
    CHECK_ARGS_AT_LEAST(2);
    ARG(lclAtom, atom);

    lclValuePtr op = *argsBegin++; // this gets checked in APPLY

    lclValueVec args(1 + argsEnd - argsBegin);
    args[0] = atom->deref();
    std::copy(argsBegin, argsEnd, args.begin() + 1);

    lclValuePtr value = APPLY(op, args.begin(), args.end());
    return atom->reset(value);
}

BUILTIN("symbol")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, token);
    return lcl::symbol(token->value());
}

BUILTIN("tan")
{
    BUILTIN_FUNCTION(tan);
}

BUILTIN("term_dialog")
{
    CHECK_ARGS_IS(0);

    RS_SCRIPTINGAPI->termDialog();

    return lcl::nilValue();
}

BUILTIN("terpri")
{
    CHECK_ARGS_IS(0);
    std::cout << std::endl;
    return lcl::nilValue();
}

BUILTIN("text_image")
{
    CHECK_ARGS_IS(6);
    AG_INT(x);
    AG_INT(y);
    AG_INT(width);
    AG_INT(height);
    ARG(lclString, text);
    AG_INT(color);

    return RS_SCRIPTINGAPI->textImage(x->value(),
                                      y->value(),
                                      width->value(),
                                      height->value(),
                                      text->value().c_str(),
                                      color->value()) ?  lcl::string(text->value()) : lcl::nilValue();
}

BUILTIN("throw")
{
    CHECK_ARGS_IS(1);
    throw *argsBegin;
}

BUILTIN("time-ms")
{
    CHECK_ARGS_IS(0);

    using namespace std::chrono;
    milliseconds ms = duration_cast<milliseconds>(
        high_resolution_clock::now().time_since_epoch()
    );

    return lcl::integer(ms.count());
}

BUILTIN("timeout")
{
    CHECK_ARGS_IS(1);
    AG_INT(timeout);
    SleeperThread::msleep(timeout->value());
    return lcl::nilValue();
}

BUILTIN("type?")
{
    CHECK_ARGS_IS(1);

    if (argsBegin->ptr()->print(true) == "nil")
    {
        return lcl::nilValue();
    }

    return lcl::type(argsBegin->ptr()->type());
}

BUILTIN("unload_dialog")
{
    CHECK_ARGS_IS(1);
    AG_INT(id);

    RS_SCRIPTINGAPI->unloadDialog(id->value());

    return lcl::nilValue();
}


BUILTIN("vals")
{
    CHECK_ARGS_IS(1);
    ARG(lclHash, hash);
    return hash->values();
}

BUILTIN("vec")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, s);
    return lcl::vector(s->begin(), s->end());
}

BUILTIN("vector")
{
    CHECK_ARGS_AT_LEAST(0);
    return lcl::vector(argsBegin, argsEnd);
}

BUILTIN("ver")
{
    CHECK_ARGS_IS(0);
    return lcl::string(Lisp_GetVersion());
}

BUILTIN("vl-consp")
{
    CHECK_ARGS_IS(1);
    ARG(lclSequence, s);

    if(s->isDotted()) {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("vl-directory-files")
{
    int count = CHECK_ARGS_AT_LEAST(0);
    int len = 0;
    String path = "./";
    lclValueVec* items;
    std::vector<std::filesystem::path> sorted_by_name;

    if (count > 0) {
        ARG(lclString, directory);
        path = directory->value();
        if (!std::filesystem::exists(path.c_str())) {
            return lcl::nilValue();
        }
        if (count > 1 && (NIL_PTR || INT_PTR) && !(count == 2 && (NIL_PTR || INT_PTR))) {
            if (NIL_PTR) {
                argsBegin++;
            }
            // pattern + dirs
            AG_INT(directories);
            switch(directories->value())
            {
                case -1:
                    for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
                        if (std::filesystem::is_directory(entry.path()))
                        {
                            sorted_by_name.push_back(entry.path().filename());
                            len++;
                        }
                    }
                    break;
                case 0:
                    for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
                        sorted_by_name.push_back(entry.path());
                        len++;
                    }
                    break;
                case 1:
                    for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
                        if (!std::filesystem::is_directory(entry.path()))
                        {
                            sorted_by_name.push_back(entry.path().filename());
                            len++;
                        }
                    }
                    break;
                default: {}
            }
        }
        else if (count > 1 && !(count == 2 && (NIL_PTR || INT_PTR))) {
            ARG(lclString, pattern);
            int dir = 3;
            if (count > 2) {
                AG_INT(directories2);
                dir = directories2->value();
                if (dir > 1 || dir < -1) {
                    dir = 0;
                }
            }
            // pattern
            bool hasExt = false;
            bool hasName = false;
            String pat = pattern->value();
            int asterix = (int) pat.find_last_of("*");
            if (asterix != -1 && (int) pat.size() >= asterix) {
                hasExt = true;
            }
            if (asterix != -1 && (int) pat.size() >= asterix && pat.size() > pat.substr(asterix+1).size() ) {
                hasName = true;
            }
            for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
                if (!std::filesystem::is_directory(entry.path()) &&
                    hasExt &&
                    hasName &&
                    (dir == 3 || dir == 1)) {
                    if ((int)entry.path().filename().string().find(pat.substr(asterix+1)) != -1 &&
                        (int)entry.path().filename().string().find(pat.substr(0, asterix)) != -1) {
                        sorted_by_name.push_back(entry.path().filename());
                        len++;
                    }
                }
                if (!std::filesystem::is_directory(entry.path()) && !hasExt &&
                    (int)entry.path().filename().string().find(pat) != -1 && (dir == 3 || dir == 1)) {
                    sorted_by_name.push_back(entry.path().filename());
                    len++;
                }
                if (std::filesystem::is_directory(entry.path()) && !hasExt &&
                    (int)entry.path().filename().string().find(pat) != -1  && dir == -1) {
                    sorted_by_name.push_back(entry.path().filename());
                    len++;
                }
                if ((int)entry.path().string().find(pat) != -1 && dir == 0) {
                    sorted_by_name.push_back(entry.path());
                    len++;
                }
            }
        }
        else {
            // directory
            for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
                if (!std::filesystem::is_directory(entry.path()))
                {
                    sorted_by_name.push_back(entry.path().filename());
                    len++;
                }
            }
        }
    }
    else {
        // current directory
        for (const auto & entry : std::filesystem::directory_iterator(path.c_str())) {
            if (!std::filesystem::is_directory(entry.path()))
            {
                sorted_by_name.push_back(entry.path().filename());
                len++;
            }
        }
    }
    std::sort(sorted_by_name.begin(), sorted_by_name.end(), compareNatPath);
    items = new lclValueVec(len);
    len = 0;
    for (const auto & filename : sorted_by_name) {
        items->at(len) = lcl::string(filename.string());
        len++;
    }
    return items->size() ? lcl::list(items) : lcl::nilValue();
}

BUILTIN("vl-file-copy")
{
    int count = CHECK_ARGS_AT_LEAST(2);
    ARG(lclString, source);
    ARG(lclString, dest);

    if (count == 3 && argsBegin->ptr()->isTrue()) {

        std::ofstream of;
        std::ios_base::openmode openmode =
            std::ios::ate | std::ios::in | std::ios::binary;
        std::ifstream file(source->value().c_str(), openmode);

        if (file.fail()) {
            return lcl::nilValue();
        }

        String data;
        data.reserve(file.tellg());
        file.seekg(0, std::ios::beg);
        data.append(std::istreambuf_iterator<char>(file.rdbuf()), std::istreambuf_iterator<char>());

        of.open(dest->value(), std::ios::app);
        if (!of) {
            return lcl::nilValue();
        }
        else {
            of << data;
            of.close();
            return lcl::integer(sizeof source->value());
        }
    }

    std::error_code err;
    std::filesystem::copy(source->value(), dest->value(), std::filesystem::copy_options::update_existing, err);
    if (err) {
        return lcl::nilValue();
    }
    return lcl::integer(sizeof source->value());
}

BUILTIN("vl-file-delete")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    if (!std::filesystem::exists(path->value().c_str())) {
        return lcl::nilValue();
    }
    if (std::filesystem::remove(path->value().c_str()))
    {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("vl-file-directory-p")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    const std::filesystem::directory_entry dir(path->value().c_str());
    if (std::filesystem::exists(path->value().c_str()) &&
        dir.is_directory()) {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("vl-file-rename")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, path);
    ARG(lclString, newName);
    if (!std::filesystem::exists(path->value().c_str())) {
        return lcl::nilValue();
    }
    std::error_code err;
    std::filesystem::rename(path->value().c_str(), newName->value().c_str(), err);
    if (err) {
        return lcl::nilValue();
    }
    return lcl::trueValue();
}

BUILTIN("vl-file-size")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    if (!std::filesystem::exists(path->value().c_str())) {
        return lcl::nilValue();
    }
    if (!std::filesystem::is_directory(path->value().c_str())) {
        return lcl::string("0");
    }
    try {
        [[maybe_unused]] auto size = std::filesystem::file_size(path->value().c_str());
        char str[50];

#ifdef _MSC_VER
        snprintf(str, 50, "%llu", size);
#else
        sprintf(str, "%lu", size);
        snprintf(str, 50, "%lu", size);
#endif
        return lcl::string(str);
    }
    catch (std::filesystem::filesystem_error&) {}
    return lcl::nilValue();
}

BUILTIN("vl-file-systime")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    if (!std::filesystem::exists(path->value().c_str())) {
        return lcl::nilValue();
    }

    std::filesystem::file_time_type ftime = std::filesystem::last_write_time(path->value().c_str());
    std::time_t cftime = to_time_t(ftime); // assuming system_clock

    char buffer[64];
    int J,M,W,D,h,m,s;

    if (strftime(buffer, sizeof buffer, "%Y %m %w %e %I %M %S", std::localtime(&cftime))) {
        sscanf (buffer,"%d %d %d %d %d %d %d",&J,&M,&W,&D,&h,&m,&s);

        lclValueVec* items = new lclValueVec(6);
        items->at(0) = new lclInteger(J);
        items->at(1) = new lclInteger(M);
        items->at(2) = new lclInteger(W);
        items->at(3) = new lclInteger(D);
        items->at(4) = new lclInteger(m);
        items->at(5) = new lclInteger(s);
        return lcl::list(items);
    }
    return lcl::nilValue();
}

BUILTIN("vl-filename-base")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);

    const std::filesystem::path p(path->value());
    return lcl::string(p.stem().string());
}

BUILTIN("vl-filename-directory")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);

    const std::filesystem::path p(path->value());
    if (!p.has_extension()) {
        return lcl::string(path->value());
    }

    const auto directory = std::filesystem::path{ p }.parent_path().string();
    return lcl::string(directory);
}

BUILTIN("vl-filename-extension")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);

    const std::filesystem::path p(path->value());
    if (!p.has_extension()) {
        return lcl::nilValue();
    }

    return lcl::string(p.extension().string());
}

BUILTIN("vl-filename-mktemp")
{
    int count = CHECK_ARGS_AT_LEAST(0);
    char num[4];
    snprintf(num, 4, "%03x", ++tmpFileCount);

    String filename = "tmpfile_";
    std::filesystem::path path("");
    std::filesystem::path p(std::filesystem::temp_directory_path());
    std::filesystem::path d("");

    filename +=  + num;
    path = p / filename;

    if (count > 0) {
        ARG(lclString, pattern);
        p = pattern->value().c_str();
        filename = p.stem().string();
        filename +=  + num;
        if (!p.has_root_path()) {
            path = std::filesystem::temp_directory_path() / d;
        }
        else {
            path = p.root_path() / p.relative_path().remove_filename();
        }
        if (p.has_extension()) {
            filename += p.extension().string();
        }
        path += filename;
    }
    if (count > 1) {
        ARG(lclString, directory);
        path = directory->value() / d;
        path += filename;
    }
    if (count == 3) {
        ARG(lclString, extension);
        path += extension->value();
    }
    return lcl::string(path.string());
}

BUILTIN("vl-mkdir")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, dir);

    if(std::filesystem::create_directory(dir->value())) {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("vl-position")
{
    CHECK_ARGS_IS(2);
    lclValuePtr op = *argsBegin++; // this gets checked in APPLY

    const lclSequence* seq = VALUE_CAST(lclSequence, *(argsBegin));
    const int length = seq->count();
    for (int i = 0; i < length; i++) {
        if(seq->item(i)->print(true) == op->print(true)) {
            return lcl::integer(i);
        }
    }
    return lcl::nilValue();
}

BUILTIN("slide_image")
{
    CHECK_ARGS_IS(5);
    AG_INT(x1);
    AG_INT(y1);
    AG_INT(width);
    AG_INT(height);
    ARG(lclString, filename);

    return RS_SCRIPTINGAPI->slideImage(x1->value(),
                                       y1->value(),
                                       width->value(),
                                       height->value(),
                                       filename->value().c_str()) ? lcl::string(filename->value()) : lcl::nilValue();

}

BUILTIN("symbol")
{
    CHECK_ARGS_IS(1);
    if(argsBegin->ptr()->type() == LCLTYPE::SYM) {
        return lcl::trueValue();
    }
    return lcl::nilValue();
}

BUILTIN("vector_image")
{
    CHECK_ARGS_IS(5);
    AG_INT(x1);
    AG_INT(y1);
    AG_INT(x2);
    AG_INT(y2);
    AG_INT(color);

    return RS_SCRIPTINGAPI->vectorImage(x1->value(),
                                        y1->value(),
                                        x2->value(),
                                        y2->value(),
                                        color->value()) ? lcl::integer(color->value()) : lcl::nilValue();
}

BUILTIN("wcmatch")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, str);
    ARG(lclString, p);
    std::vector<String> StringList;
    String del = ",";
    String pat = p->value();
    auto pos = pat.find(del);

    while (pos != String::npos) {
        StringList.push_back(pat.substr(0, pos));
        pat.erase(0, pos + del.length());
        pos = pat.find(del);
    }
    StringList.push_back(pat);
    for (auto &it : StringList) {
        String pattern = it;
        String expr = "";
        bool exclude = false;
        bool open_br = false;
        for (auto &ch : it) {
            switch (ch) {
                case '#':
                    expr += "(\\d)";
                    break;
                case '@':
                    expr += "[A-Za-zÀ-ȕ]";
                    break;
                case ' ':
                    expr += "[ ]+";
                    break;
                case '.':
                    expr += "([^(A-Za-z0-9 )]{1,})";
                    break;
                case '*':
                    expr += "(.*)";
                    break;
                case '?':
                    expr += "[A-Za-zÀ-ȕ0-9_ ]";
                    break;
                case '~': {
                    if (open_br) {
                        expr += "^";
                    } else {
                        expr += "[^";
                    exclude = true;
                    }
                    break;
                }
                case '[':
                    expr += "[";
                    open_br = true;
                    break;
                case ']': {
                    expr += "]{1}";
                    open_br = false;
                    break;
                }
                case '`':
                    expr += "//";
                    break;
                default: {
                    expr += ch;
                }
            }
        }
        if (exclude) {
            expr += "]*";
        }
        std::regex e (expr);
        if (std::regex_match (str->value(),e)) {
            return lcl::trueValue();
        }
    }
    return lcl::nilValue();
}

BUILTIN("with-meta")
{
    CHECK_ARGS_IS(2);
    lclValuePtr obj  = *argsBegin++;
    lclValuePtr meta = *argsBegin++;
    return obj->withMeta(meta);
}

BUILTIN("write-line")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    //multi
    ARG(lclString, str);

    if (count == 1)
    {
        return lcl::string(str->value());
    }

    ARG(lclFile, pf);

    return pf->writeLine(str->value());
}

BUILTIN("write-char")
{
    int count = CHECK_ARGS_AT_LEAST(1);
    AG_INT(c);

    std::cout << itoa64(c->value()) << std::endl;

    if (count == 1)
    {
        return lcl::integer(c->value());
    }

    ARG(lclFile, pf);

    return pf->writeChar(itoa64(c->value()));
}

BUILTIN("zero?")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::REAL)
    {
        lclDouble* val = VALUE_CAST(lclDouble, EVAL(*argsBegin, NULL));
        return lcl::boolean(val->value() == 0.0);
    }
    else if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::INT)
    {
        lclInteger* val = VALUE_CAST(lclInteger, EVAL(*argsBegin, NULL));
        return lcl::boolean(val->value() == 0);
    }
    return lcl::falseValue();
}

BUILTIN("zerop")
{
    CHECK_ARGS_IS(1);
    if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::REAL)
    {
        lclDouble* val = VALUE_CAST(lclDouble, EVAL(*argsBegin, NULL));
        return val->value() == 0 ? lcl::trueValue() : lcl::nilValue();
    }
    else if (EVAL(*argsBegin, NULL)->type() == LCLTYPE::INT)
    {
        lclInteger* val = VALUE_CAST(lclInteger, EVAL(*argsBegin, NULL));
        return val->value() == 0 ? lcl::trueValue() : lcl::nilValue();
    }
    return lcl::nilValue();
}

BUILTIN("itoa")
{
    CHECK_ARGS_IS(1);
    ARG(lclInteger, num);
    return lcl::string(std::to_string(num->value()));
}

BUILTIN("atoi")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);
    try {
        return lcl::integer(std::stoi(str->value()));
    } catch (...) {
        return lcl::integer(0);
    }
}

BUILTIN("atof")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, str);
    try {
        return lcl::ldouble(std::stod(str->value()));
    } catch (...) {
        return lcl::ldouble(0.0);
    }
}

BUILTIN("rtos")
{
    int args = CHECK_ARGS_BETWEEN(1, 3);
    double val = 0.0;
    if (argsBegin->ptr()->type() == LCLTYPE::INT) {
        val = double(VALUE_CAST(lclInteger, *argsBegin++)->value());
    } else {
        ARG(lclDouble, d);
        val = d->value();
    }

    int mode = 2; // 2 = Dezimal (Standard)
    int prec = 4; // Nachkommastellen
    if (args >= 2) {
        ARG(lclInteger, m);
        mode = m->value();
    }
    if (args == 3) {
        ARG(lclInteger, p);
        prec = std::clamp(p->value(), 0, 15);
    }

    char fmt = (mode == 1) ? 'E' : 'f';
    return lcl::string(QString::number(val, fmt, prec).toStdString());
}

BUILTIN("strcase")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    ARG(lclString, str);
    bool toLower = false;
    if (args == 2 && !NIL_PTR && !FALSE_PTR) {
        toLower = true;
    }
    QString qstr = QString::fromStdString(str->value());
    return lcl::string((toLower ? qstr.toLower() : qstr.toUpper()).toStdString());
}

BUILTIN("substr")
{
    int args = CHECK_ARGS_BETWEEN(2, 3);
    ARG(lclString, str);
    ARG(lclInteger, start);

    // AutoLISP substr ist 1-basiert!
    int pos = std::max(0, start->value() - 1);
    const String& s = str->value();
    if (pos >= static_cast<int>(s.size())) {
        return lcl::string("");
    }

    if (args == 3) {
        ARG(lclInteger, len);
        if (len->value() <= 0) {
            return lcl::string("");
        }
        return lcl::string(s.substr(pos, len->value()));
    }
    return lcl::string(s.substr(pos));
}

BUILTIN("wcmatch")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, str);
    ARG(lclString, pattern);

    // AutoLISP Wildcards (*, ?, # für Ziffer, @ für Buchstabe) in Regex übersetzen
    QString rxStr = "^";
    for (char c : pattern->value()) {
        switch (c) {
            case '*': rxStr += ".*"; break;
            case '?': rxStr += "."; break;
            case '#': rxStr += "[0-9]"; break;
            case '@': rxStr += "[A-Za-z]"; break;
            case '.': case '+': case '(': case ')': case '[': case ']':
            case '{': case '}': case '^': case '$': case '|': case '\\':
                rxStr += '\\';
                rxStr += c;
                break;
            default:
                rxStr += c;
                break;
        }
    }
    rxStr += "$";

    QRegularExpression rx(rxStr);
    return rx.match(QString::fromStdString(str->value())).hasMatch()
        ? lcl::trueValue() : lcl::nilValue();
}

BUILTIN("vl-princ-to-string")
{
    CHECK_ARGS_IS(1);
    return lcl::string((*argsBegin)->print(false));
}

BUILTIN("vl-prin1-to-string")
{
    CHECK_ARGS_IS(1);
    return lcl::string((*argsBegin)->print(true));
}

BUILTIN("vl-string-trim")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, charSet);
    ARG(lclString, str);
    const String& s = str->value();
    const String& chars = charSet->value();
    size_t first = s.find_first_not_of(chars);
    if (first == String::npos) return lcl::string("");
    size_t last = s.find_last_not_of(chars);
    return lcl::string(s.substr(first, last - first + 1));
}

BUILTIN("vl-string-left-trim")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, charSet);
    ARG(lclString, str);
    size_t first = str->value().find_first_not_of(charSet->value());
    return (first == String::npos) ? lcl::string("") : lcl::string(str->value().substr(first));
}

BUILTIN("vl-string-right-trim")
{
    CHECK_ARGS_IS(2);
    ARG(lclString, charSet);
    ARG(lclString, str);
    size_t last = str->value().find_last_not_of(charSet->value());
    return (last == String::npos) ? lcl::string("") : lcl::string(str->value().substr(0, last + 1));
}

BUILTIN("vl-string-search")
{
    int args = CHECK_ARGS_BETWEEN(2, 3);
    ARG(lclString, pattern);
    ARG(lclString, str);
    size_t startPos = 0;
    if (args == 3 && !NIL_PTR) {
        ARG(lclInteger, pos);
        startPos = std::max(0, pos->value());
    }
    size_t found = str->value().find(pattern->value(), startPos);
    return (found != String::npos) ? lcl::integer(static_cast<int>(found)) : lcl::nilValue();
}

BUILTIN("vl-string-subst")
{
    int args = CHECK_ARGS_BETWEEN(3, 4);
    ARG(lclString, newStr);
    ARG(lclString, pattern);
    ARG(lclString, str);
    size_t startPos = 0;
    if (args == 4 && !NIL_PTR) {
        ARG(lclInteger, pos);
        startPos = std::max(0, pos->value());
    }
    String res = str->value();
    size_t found = res.find(pattern->value(), startPos);
    if (found != String::npos) {
        res.replace(found, pattern->value().length(), newStr->value());
    }
    return lcl::string(res);
}
//Paket 2: Dateien, Pfade & System (findfile, getenv, vl-directory-files, vl-filename-*)
BUILTIN("getenv")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, var);
    const char* val = std::getenv(var->value().c_str());
    return val ? lcl::string(val) : lcl::nilValue();
}

BUILTIN("findfile")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, filename);
    std::error_code ec;
    std::filesystem::path p(filename->value());
    if (std::filesystem::exists(p, ec) && !std::filesystem::is_directory(p, ec)) {
        return lcl::string(std::filesystem::canonical(p, ec).string());
    }
    // Auch im Verzeichnis der aktuellen Zeichnung suchen
    if (RS_Graphic* g = RS_SCRIPTINGAPI->getGraphic()) {
        QString docFile = g->getFilename();
        if (!docFile.isEmpty()) {
            std::filesystem::path docDir = std::filesystem::path(docFile.toStdString()).parent_path();
            std::filesystem::path candidate = docDir / p;
            if (std::filesystem::exists(candidate, ec) && !std::filesystem::is_directory(candidate, ec)) {
                return lcl::string(std::filesystem::canonical(candidate, ec).string());
            }
        }
    }
    return lcl::nilValue();
}

BUILTIN("vl-filename-base")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    return lcl::string(std::filesystem::path(path->value()).stem().string());
}

BUILTIN("vl-filename-directory")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    return lcl::string(std::filesystem::path(path->value()).parent_path().string());
}

BUILTIN("vl-filename-extension")
{
    CHECK_ARGS_IS(1);
    ARG(lclString, path);
    return lcl::string(std::filesystem::path(path->value()).extension().string());
}

BUILTIN("vl-directory-files")
{
    int args = CHECK_ARGS_BETWEEN(0, 3);
    std::filesystem::path dir = std::filesystem::current_path();
    QString pattern = "*";
    int directories = 0; // 0 = Dateien & Ordner, -1 = nur Ordner, 1 = nur Dateien

    if (args >= 1 && !NIL_PTR) {
        ARG(lclString, d);
        if (!d->value().empty()) {
            dir = d->value();
        }
    }
    if (args >= 2 && !NIL_PTR) {
        ARG(lclString, pat);
        if (!pat->value().empty()) {
            pattern = QString::fromStdString(pat->value());
        }
    }
    if (args == 3 && !NIL_PTR) {
        ARG(lclInteger, dirFlag);
        directories = dirFlag->value();
    }

    std::error_code ec;
    if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
        return lcl::nilValue();
    }

    QRegularExpression rx(QRegularExpression::wildcardToRegularExpression(pattern));
    lclValueVec* items = new lclValueVec();

    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        bool isDir = entry.is_directory(ec);
        if (directories == -1 && !isDir) continue;
        if (directories == 1 && isDir) continue;

        String fname = entry.path().filename().string();
        if (rx.match(QString::fromStdString(fname)).hasMatch()) {
            items->push_back(lcl::string(fname));
        }
    }

    if (items->empty()) {
        delete items;
        return lcl::nilValue();
    }
    return lcl::list(items);
}
//Paket 3: Geometrie & Listen (distance, inters, last, vl-remove, vl-remove-if, vl-remove-if-not, vl-position, vl-sort)
BUILTIN("distance")
{
    CHECK_ARGS_IS(2);
    ARG(lclSequence, pnt1);
    ARG(lclSequence, pnt2);
    RS_Vector p1, p2;
    LCL_CHECK(extractPoint(pnt1, p1) && extractPoint(pnt2, p2), "Invalid point format");
    return lcl::ldouble(p1.distanceTo(p2));
}

BUILTIN("inters")
{
    int args = CHECK_ARGS_BETWEEN(4, 5);
    ARG(lclSequence, pnt1);
    ARG(lclSequence, pnt2);
    ARG(lclSequence, pnt3);
    ARG(lclSequence, pnt4);

    RS_Vector p1, p2, p3, p4;
    LCL_CHECK(extractPoint(pnt1, p1) && extractPoint(pnt2, p2) &&
              extractPoint(pnt3, p3) && extractPoint(pnt4, p4), "Invalid point format");

    bool onSeg = true;
    if (args == 5 && (NIL_PTR || FALSE_PTR)) {
        onSeg = false; // nil => unendliche Geraden schneiden
    }

    double denom = (p1.x - p2.x) * (p3.y - p4.y) - (p1.y - p2.y) * (p3.x - p4.x);
    if (std::abs(denom) < 1e-12) {
        return lcl::nilValue(); // Parallel oder kollinear
    }

    double t = ((p1.x - p3.x) * (p3.y - p4.y) - (p1.y - p3.y) * (p3.x - p4.x)) / denom;
    double u = -((p1.x - p2.x) * (p1.y - p3.y) - (p1.y - p2.y) * (p1.x - p3.x)) / denom;

    if (onSeg && (t < -1e-9 || t > 1.0 + 1e-9 || u < -1e-9 || u > 1.0 + 1e-9)) {
        return lcl::nilValue(); // Schnittpunkt liegt außerhalb der Strecken
    }

    double ix = p1.x + t * (p2.x - p1.x);
    double iy = p1.y + t * (p2.y - p1.y);
    double iz = p1.z + t * (p2.z - p1.z);

    if (pnt1->count() == 2 && pnt2->count() == 2 && pnt3->count() == 2 && pnt4->count() == 2) {
        return lcl::list(lcl::ldouble(ix), lcl::ldouble(iy));
    }
    return lcl::list(lcl::ldouble(ix), lcl::ldouble(iy), lcl::ldouble(iz));
}

BUILTIN("last")
{
    CHECK_ARGS_IS(1);
    if (NIL_PTR) return lcl::nilValue();
    ARG(lclSequence, seq);
    return seq->isEmpty() ? lcl::nilValue() : seq->item(seq->count() - 1);
}

BUILTIN("vl-position")
{
    CHECK_ARGS_IS(2);
    lclValuePtr target = *argsBegin++;
    if (NIL_PTR) return lcl::nilValue();
    ARG(lclSequence, seq);

    for (int i = 0; i < seq->count(); ++i) {
        if (seq->item(i)->isEqualTo(target.ptr())) {
            return lcl::integer(i);
        }
    }
    return lcl::nilValue();
}

BUILTIN("vl-remove")
{
    CHECK_ARGS_IS(2);
    lclValuePtr target = *argsBegin++;
    if (NIL_PTR) return lcl::nilValue();
    ARG(lclSequence, seq);

    lclValueVec* items = new lclValueVec();
    for (int i = 0; i < seq->count(); ++i) {
        if (!seq->item(i)->isEqualTo(target.ptr())) {
            items->push_back(seq->item(i));
        }
    }
    if (items->empty()) {
        delete items;
        return lcl::nilValue();
    }
    return lcl::list(items);
}

BUILTIN("vl-remove-if")
{
    CHECK_ARGS_IS(2);
    lclValuePtr pred = *argsBegin++;
    if (pred->type() == LCLTYPE::SYM || pred->type() == LCLTYPE::LIST) {
        pred = EVAL(pred, nullptr);
    }
    if (NIL_PTR) return lcl::nilValue();
    ARG(lclSequence, seq);

    lclValueVec* items = new lclValueVec();
    lclValueVec callArg(1);
    for (int i = 0; i < seq->count(); ++i) {
        callArg[0] = seq->item(i);
        if (!APPLY(pred, callArg.begin(), callArg.end())->isTrue()) {
            items->push_back(seq->item(i));
        }
    }
    if (items->empty()) {
        delete items;
        return lcl::nilValue();
    }
    return lcl::list(items);
}

BUILTIN("vl-remove-if-not")
{
    CHECK_ARGS_IS(2);
    lclValuePtr pred = *argsBegin++;
    if (pred->type() == LCLTYPE::SYM || pred->type() == LCLTYPE::LIST) {
        pred = EVAL(pred, nullptr);
    }
    if (NIL_PTR) return lcl::nilValue();
    ARG(lclSequence, seq);

    lclValueVec* items = new lclValueVec();
    lclValueVec callArg(1);
    for (int i = 0; i < seq->count(); ++i) {
        callArg[0] = seq->item(i);
        if (APPLY(pred, callArg.begin(), callArg.end())->isTrue()) {
            items->push_back(seq->item(i));
        }
    }
    if (items->empty()) {
        delete items;
        return lcl::nilValue();
    }
    return lcl::list(items);
}

BUILTIN("vl-sort")
{
    CHECK_ARGS_IS(2);
    if (NIL_PTR) {
        argsBegin++;
        return lcl::nilValue();
    }
    ARG(lclSequence, seq);
    lclValuePtr comp = *argsBegin++;
    if (comp->type() == LCLTYPE::SYM || comp->type() == LCLTYPE::LIST) {
        comp = EVAL(comp, nullptr);
    }

    lclValueVec* items = new lclValueVec(seq->begin(), seq->end());
    std::stable_sort(items->begin(), items->end(), [&comp](const lclValuePtr& a, const lclValuePtr& b) {
        lclValueVec callArgs = { a, b };
        return APPLY(comp, callArgs.begin(), callArgs.end())->isTrue();
    });
    return lcl::list(items);
}
//2. Lisp-Builtins in rs_lisp_core.cpp (ssmemb, sssetfirst, tblsearch, tblnext, snvalid)
BUILTIN("ssmemb")
{
    CHECK_ARGS_IS(2);
    ARG(lclEname, ename);
    ARG(lclSelectionSet, ss);
    return RS_SCRIPTINGAPI->ssmemb(ename->value(), ss->value())
        ? lcl::ename(ename->value()) : lcl::nilValue();
}

BUILTIN("sssetfirst")
{
    CHECK_ARGS_IS(2);
    // Erstes Argument ist in AutoLISP immer nil (Grips-Set)
    argsBegin++;
    if (NIL_PTR) {
        RS_SCRIPTINGAPI->sssetfirst(0);
        return lcl::nilValue();
    }
    ARG(lclSelectionSet, ss);
    if (RS_SCRIPTINGAPI->sssetfirst(ss->value())) {
        return lcl::list(lcl::nilValue(), lcl::selectionset(ss->value()));
    }
    return lcl::nilValue();
}

BUILTIN("snvalid")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    ARG(lclString, symName);
    bool allowPipe = (args == 2 && !NIL_PTR && !FALSE_PTR);

    const String& s = symName->value();
    if (s.empty() || s.size() > 255) {
        return lcl::nilValue();
    }
    for (char c : s) {
        switch (c) {
            case '<': case '>': case '/': case '\\': case '"':
            case ':': case ';': case '?': case '*': case ',':
            case '=': case '`':
                return lcl::nilValue();
            case '|':
                if (!allowPipe) return lcl::nilValue();
                break;
            default:
                break;
        }
    }
    return lcl::trueValue();
}

static lclValuePtr buildLispSymbolRecord(const RS_ScriptingApiData& d)
{
    lclValueVec* rec = new lclValueVec();

    auto addDotted = [&](int code, lclValuePtr val) {
        lclValueVec* p = new lclValueVec(3);
        (*p)[0] = lcl::integer(code);
        (*p)[1] = lcl::symbol(".");
        (*p)[2] = val;
        rec->push_back(lcl::list(p));
    };
    auto addPoint = [&](int code, const RS_Vector& v, bool is2D = false) {
        lclValueVec* pt = new lclValueVec(is2D ? 3 : 4);
        (*pt)[0] = lcl::integer(code);
        (*pt)[1] = lcl::ldouble(v.x);
        (*pt)[2] = lcl::ldouble(v.y);
        if (!is2D) (*pt)[3] = lcl::ldouble(v.z);
        rec->push_back(lcl::list(pt));
    };

    addDotted(0, lcl::string(d.etype.toStdString()));
    const QString& symName = (d.etype == "LAYER") ? d.layer : d.block;
    addDotted(2, lcl::string(symName.toStdString()));
    if (!d.gc_70.empty()) addDotted(70, lcl::integer(d.gc_70.front()));

    if (d.etype == "LAYER") {
        if (!d.gc_62.empty()) addDotted(62, lcl::integer(d.gc_62.front()));
        if (!d.linetype.isEmpty()) addDotted(6, lcl::string(d.linetype.toStdString()));
    }
    else if (d.etype == "BLOCK") {
        if (!d.gc_10.empty()) addPoint(10, d.gc_10.front());
        if (!d.handle.isEmpty()) addDotted(-2, lcl::string(d.handle.toStdString()));
    }
    else if (d.etype == "LTYPE") {
        addDotted(3, lcl::string(d.text.toStdString()));
        if (!d.gc_72.empty()) addDotted(72, lcl::integer(d.gc_72.front()));
        if (!d.gc_73.empty()) addDotted(73, lcl::integer(d.gc_73.front()));
        if (!d.gc_41.empty()) addDotted(40, lcl::ldouble(d.gc_41.front()));
        for (double dash : d.gc_40) addDotted(49, lcl::ldouble(dash));
    }
    else if (d.etype == "STYLE") {
        if (!d.gc_40.empty()) addDotted(40, lcl::ldouble(d.gc_40.front()));
        if (!d.gc_41.empty()) addDotted(41, lcl::ldouble(d.gc_41.front()));
        if (!d.gc_50.empty()) addDotted(50, lcl::ldouble(d.gc_50.front()));
        if (!d.gc_71.empty()) addDotted(71, lcl::integer(d.gc_71.front()));
        if (!d.gc_42.empty()) addDotted(42, lcl::ldouble(d.gc_42.front()));
        addDotted(3, lcl::string(d.style.toStdString()));
    }
    else if (d.etype == "DIMSTYLE") {
        if (!d.gc_40.empty()) addDotted(40, lcl::ldouble(d.gc_40.front()));
        if (!d.gc_41.empty()) addDotted(41, lcl::ldouble(d.gc_41.front()));
        if (!d.gc_42.empty()) addDotted(42, lcl::ldouble(d.gc_42.front()));
        if (!d.gc_44.empty()) addDotted(44, lcl::ldouble(d.gc_44.front()));
    }
    else if (d.etype == "UCS") {
        if (!d.gc_10.empty()) addPoint(10, d.gc_10.front());
        if (!d.gc_11.empty()) addPoint(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPoint(12, d.gc_12.front());
        if (!d.gc_71.empty()) addDotted(71, lcl::integer(d.gc_71.front()));
    }
    else if (d.etype == "VIEW") {
        if (!d.gc_40.empty()) addDotted(40, lcl::ldouble(d.gc_40.front()));
        if (!d.gc_41.empty()) addDotted(41, lcl::ldouble(d.gc_41.front()));
        if (!d.gc_10.empty()) addPoint(10, d.gc_10.front(), true);
        if (!d.gc_11.empty()) addPoint(11, d.gc_11.front());
        if (!d.gc_12.empty()) addPoint(12, d.gc_12.front());
        if (!d.gc_42.empty()) addDotted(42, lcl::ldouble(d.gc_42.front()));
        if (!d.gc_50.empty()) addDotted(50, lcl::ldouble(d.gc_50.front()));
    }

    return lcl::list(rec);
}

BUILTIN("tblsearch")
{
    int args = CHECK_ARGS_BETWEEN(2, 3);
    ARG(lclString, tableName);
    ARG(lclString, symbolName);
    bool setNext = (args == 3 && !NIL_PTR && !FALSE_PTR);

    RS_ScriptingApiData d;
    if (!RS_SCRIPTINGAPI->tblsearch(QString::fromStdString(tableName->value()),
                                    QString::fromStdString(symbolName->value()),
                                    setNext, d)) {
        return lcl::nilValue();
    }
    return buildLispSymbolRecord(d);
}

BUILTIN("tblnext")
{
    int args = CHECK_ARGS_BETWEEN(1, 2);
    ARG(lclString, tableName);
    bool rewind = (args == 2 && !NIL_PTR && !FALSE_PTR);

    RS_ScriptingApiData d;
    if (!RS_SCRIPTINGAPI->tblnext(QString::fromStdString(tableName->value()), rewind, d)) {
        return lcl::nilValue();
    }
    return buildLispSymbolRecord(d);
}

static String printValues(lclValueIter begin, lclValueIter end,
                          const String& sep, bool readably)
{
    String out;
    if (begin != end) {
        out += (*begin)->print(readably);
        ++begin;
    }
    for (; begin != end; ++begin) {
        out += sep;
        out += (*begin)->print(readably);
    }
    return out;
}

static int countValues(lclValueIter begin, lclValueIter end)
{
    int count = 0;
    for (; begin != end; ++begin) {
        if (const lclSequence* seq = DYNAMIC_CAST(lclSequence, *begin)) {
            count += seq->count();
        } else {
            count += 1;
        }
    }
    return count;
}

static bool parseLispDxfPoint(const lclSequence* list, std::vector<RS_Vector>& target)
{
    if (list->count() < 3) {
        return false;
    }
    auto toDouble = [](lclValuePtr v) -> double {
        if (v->type() == LCLTYPE::INT) {
            return double(VALUE_CAST(lclInteger, v)->value());
        }
        return VALUE_CAST(lclDouble, v)->value();
    };

    RS_Vector pnt;
    pnt.x = toDouble(list->item(1));
    pnt.y = toDouble(list->item(2));
    if (list->count() > 3) {
        pnt.z = toDouble(list->item(3));
    }
    target.push_back(pnt);
    return true;
}

bool getApiData(lclValueVec* items, RS_ScriptingApiData &apiData)
{
    if (!items) {
        return false;
    }

    for (const auto& item : *items) {
        const lclList* list = DYNAMIC_CAST(lclList, item);
        if (!list || list->count() < 2) {
            continue;
        }

        const lclInteger* gc = DYNAMIC_CAST(lclInteger, list->item(0));
        if (!gc) {
            continue;
        }

        // Dotted Pair (gc . val) hat count() == 3 und item(1) == "."
        int valIdx = list->isDotted() ? 2 : 1;
        if (list->count() <= valIdx) {
            continue;
        }
        lclValuePtr val = list->item(valIdx);

        auto getDouble = [&]() -> double {
            if (val->type() == LCLTYPE::INT) return double(VALUE_CAST(lclInteger, val)->value());
            return VALUE_CAST(lclDouble, val)->value();
        };
        auto getInt = [&]() -> int {
            if (val->type() == LCLTYPE::REAL) return static_cast<int>(VALUE_CAST(lclDouble, val)->value());
            return VALUE_CAST(lclInteger, val)->value();
        };
        auto getStr = [&]() -> QString {
            return QString::fromStdString(VALUE_CAST(lclString, val)->value());
        };

        switch (gc->value()) {
            case -3: {
                for (int appIdx = 1; appIdx < list->count(); ++appIdx) {
                    const lclSequence* appSeq = DYNAMIC_CAST(lclSequence, list->item(appIdx));
                    if (!appSeq || appSeq->count() < 1) continue;
                    const lclString* appStr = DYNAMIC_CAST(lclString, appSeq->item(0));
                    if (!appStr) continue;

                    apiData.xdata.push_back(std::make_shared<DRW_Variant>(1001, appStr->value()));

                    for (int tagIdx = 1; tagIdx < appSeq->count(); ++tagIdx) {
                        const lclList* tagList = DYNAMIC_CAST(lclList, appSeq->item(tagIdx));
                        if (!tagList || tagList->count() < 2) continue;
                        const lclInteger* xCode = DYNAMIC_CAST(lclInteger, tagList->item(0));
                        if (!xCode) continue;

                        int xValIdx = tagList->isDotted() ? 2 : 1;
                        if (tagList->count() <= xValIdx) continue;
                        lclValuePtr xVal = tagList->item(xValIdx);

                        if (const lclString* xs = DYNAMIC_CAST(lclString, xVal)) {
                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode->value(), xs->value(), xCode->value() == 1003));
                        } else if (const lclInteger* xi = DYNAMIC_CAST(lclInteger, xVal)) {
                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode->value(), static_cast<std::int32_t>(xi->value())));
                        } else if (const lclDouble* xd = DYNAMIC_CAST(lclDouble, xVal)) {
                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode->value(), xd->value()));
                        } else if (!tagList->isDotted() && tagList->count() >= 3) {
                            auto getD = [](lclValuePtr v) -> double {
                                if (v->type() == LCLTYPE::INT) return double(VALUE_CAST(lclInteger, v)->value());
                                return VALUE_CAST(lclDouble, v)->value();
                            };
                            double x = getD(tagList->item(1));
                            double y = getD(tagList->item(2));
                            double z = tagList->count() > 3 ? getD(tagList->item(3)) : 0.0;
                            apiData.xdata.push_back(std::make_shared<DRW_Variant>(xCode->value(), DRW_Coord(x, y, z)));
                        }
                    }
                }
                break;
            }
            case -1: {
                if (const lclEname* en = DYNAMIC_CAST(lclEname, val)) {
                    apiData.id.push_back(en->value());
                } else if (const lclString* st = DYNAMIC_CAST(lclString, val)) {
                    apiData.id.push_back(RS_SCRIPTINGAPI->getEntityId(st->value()));
                }
                break;
            }
            case 0:  apiData.etype = getStr().toUpper(); break;
            case 1:  apiData.text  = getStr(); break;
            case 2:  apiData.block = getStr(); break;
            case 6: {
                apiData.linetype = getStr();
                apiData.pen.setLineType(LC_LineTypeNames::nameToLineType(apiData.linetype));
                break;
            }
            case 7:  apiData.style = getStr(); break;
            case 8:  apiData.layer = getStr(); break;

            case 10: if (!parseLispDxfPoint(list, apiData.gc_10)) return false; break;
            case 11: if (!parseLispDxfPoint(list, apiData.gc_11)) return false; break;
            case 12: if (!parseLispDxfPoint(list, apiData.gc_12)) return false; break;
            case 13: if (!parseLispDxfPoint(list, apiData.gc_13)) return false; break;
            case 14: if (!parseLispDxfPoint(list, apiData.gc_14)) return false; break;
            case 15: if (!parseLispDxfPoint(list, apiData.gc_15)) return false; break;
            case 16: if (!parseLispDxfPoint(list, apiData.gc_16)) return false; break;

            case 40: apiData.gc_40.push_back(getDouble()); break;
            case 41: apiData.gc_41.push_back(getDouble()); break;
            case 42: apiData.gc_42.push_back(getDouble()); break;
            case 43: apiData.gc_43.push_back(getDouble()); break;
            case 44: apiData.gc_44.push_back(getDouble()); break;
            case 45: apiData.gc_45.push_back(getDouble()); break;

            case 48: {
                int w = static_cast<int>(getDouble());
                if (w >= 0) w *= 100;
                apiData.gc_lineWidth.push_back(w);
                apiData.pen.setWidth(RS2::intToLineWidth(w));
                break;
            }

            case 50: apiData.gc_50.push_back(getDouble()); break;
            case 51: apiData.gc_51.push_back(getDouble()); break;
            case 52: apiData.gc_52.push_back(getDouble()); break;
            case 53: apiData.gc_53.push_back(getDouble()); break;

            case 62: {
                int c = getInt();
                apiData.gc_62.push_back(c);
                apiData.pen.setColor(LC_ColorNumbers::numberToColor(c));
                break;
            }
            case 70: apiData.gc_70.push_back(getInt()); break;
            case 71: apiData.gc_71.push_back(getInt()); break;
            case 72: apiData.gc_72.push_back(getInt()); break;
            case 73: apiData.gc_73.push_back(getInt()); break;

            case 100: apiData.gc_100.push_back(getStr()); break;
            case 281: apiData.gc_281.push_back(getInt()); break;
            case 282: apiData.gc_282.push_back(getInt()); break;
            case 283: apiData.gc_283.push_back(getInt()); break;
            case 402: apiData.gc_402.push_back(getInt()); break;
            default:
                break;
        }
    }
    return true;
}

void installCore(lclEnvPtr env)
{
    env->set("PAUSE", lcl::string("\\"));
    for (auto it = handlers.begin(), end = handlers.end(); it != end; ++it) {
        lclBuiltIn* handler = *it;
        env->set(handler->name(), handler);
    }
}

#endif // DEVELOPER
