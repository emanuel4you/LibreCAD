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
#include "rs_lisp_string.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Adapted from: http://stackoverflow.com
String stringPrintf(const char* fmt, ...)
{
    int size = std::max<int>(static_cast<int>(std::strlen(fmt)) * 2, 64);
    String str;
    va_list ap;

    while (true) {
        str.resize(size);
        va_start(ap, fmt);
        int n = std::vsnprintf(str.data(), size, fmt, ap);
        va_end(ap);

        if (n > -1 && n < size) {
            str.resize(n);
            return str;
        }
        if (n > -1) {
            size = n + 1;
        } else {
            size *= 2;
        }
    }
}

String copyAndFree(char* mallocedString)
{
    if (!mallocedString) {
        return String();
    }
    String ret(mallocedString);
    std::free(mallocedString);
    return ret;
}

String escape(const String& in)
{
    String out;
    out.reserve(in.size() * 2 + 2);
    out += '"';
    for (char c : in) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            case '"':  out += "\\\""; break;
            default:   out += c;      break;
        }
    }
    out += '"';
    return out;
}

static char unescapeChar(char c)
{
    switch (c) {
        case '\\': return '\\';
        case 'n':  return '\n';
        case 'r':  return '\r';
        case 't':  return '\t';
        case '"':  return '"';
        default:   return c;
    }
}

String unescape(const String& in)
{
    if (in.size() < 2) {
        return String();
    }

    String out;
    out.reserve(in.size() - 2);

    for (auto it = in.begin() + 1, end = in.end() - 1; it != end; ++it) {
        char c = *it;
        if (c == '\\') {
            ++it;
            if (it == end) {
                break;
            }
            out += unescapeChar(*it);
        } else {
            out += c;
        }
    }
    return out;
}

#endif // DEVELOPER
