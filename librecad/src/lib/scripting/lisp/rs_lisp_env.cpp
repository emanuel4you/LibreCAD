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

#include "rs_lisp_env.h"
#include "rs_lisp_types.h"

#include <iostream>
#include <algorithm>

lclEnvPtr replEnv(new lclEnv);
lclEnvPtr shadowEnv(new lclEnv);
lclEnvPtr dclEnv(new lclEnv);

lclEnv::lclEnv(lclEnvPtr outer)
    : m_outer(outer)
{
    TRACE_ENV("Creating lclEnv %p, outer=%p\n", this, m_outer.ptr());
}

lclEnv::lclEnv(lclEnvPtr outer, const StringVec& bindings,
               lclValueIter argsBegin, lclValueIter argsEnd)
    : m_outer(outer)
{
    TRACE_ENV("Creating lclEnv %p, outer=%p\n", this, m_outer.ptr());
    setLamdaMode(true);
    const size_t n = bindings.size();
    m_bindings.reserve(n);

    for (const auto& it : bindings) {
        // Fix: && statt ||, damit "&" und "/" nicht in m_bindings landen
        if (it != "&" && it != "/") {
            m_bindings.push_back(it);
        }
    }

    auto it = argsBegin;
    for (size_t i = 0; i < n; i++) {
        if (bindings[i] == "&" || bindings[i] == "/") {
            LCL_CHECK(i == n - 2, "There must be one parameter after the & or /");
            set(bindings[n - 1], lcl::list(it, argsEnd));
            return;
        }
        LCL_CHECK(it != argsEnd, "Not enough parameters");
        set(bindings[i], *it);
        ++it;
    }

    LCL_CHECK(it == argsEnd, "Too many parameters");
}

lclEnv::~lclEnv()
{
    TRACE_ENV("Destroying lclEnv %p, outer=%p\n", this, m_outer.ptr());
}

lclEnvPtr lclEnv::find(const String& symbol)
{
    for (lclEnvPtr env = this; env; env = env->m_outer) {
        if (env->m_map.find(symbol) != env->m_map.end()) {
            return env;
        }
    }
    return nullptr;
}

lclValuePtr lclEnv::get(const String& symbol)
{
    for (lclEnvPtr env = this; env; env = env->m_outer) {
        auto it = env->m_map.find(symbol);
        if (it != env->m_map.end()) {
            return it->second;
        }
    }
    LCL_FAIL("'%s' not found", symbol.c_str());
    return lcl::nilValue();
}

lclValuePtr lclEnv::set(const String& symbol, lclValuePtr value)
{
    if (isLamda()) {
        for (const auto& it : m_bindings) {
            if (symbol == it) {
                m_map[symbol] = value;
                return value;
            }
        }
        if (m_outer) {
            return m_outer->set(symbol, value);
        }
    }
    m_map[symbol] = value;
    return value;
}

lclEnvPtr lclEnv::getRoot()
{
    for (lclEnvPtr env = this; ; env = env->m_outer) {
        if (!env->m_outer) {
            return env;
        }
    }
}

#endif // DEVELOPER
