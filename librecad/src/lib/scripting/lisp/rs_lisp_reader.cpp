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

#include "rs_lisp_lcl.h"
#include "rs_lisp_types.h"

#include <regex>
#include <fstream>
#include <iostream>
#include <memory>
#include <cstring>

#include <QDebug>
#include <QObject>

static const std::regex intRegex("^[-+]?\\d+$");
static const std::regex floatRegex("^[+-]?\\d+\\.\\d+$");
static const std::regex closeRegex("[\\)\\]}]");
static const std::regex dclRegex("^[A-Za-z0-9_]+");

static const std::regex whitespaceRegex("[\\s,]+|;.*|//.*");
static const std::regex tokenRegexes[] = {
    std::regex("~@"),
    std::regex("[\\[\\]{}()'`~^@]"),
    std::regex("\"(?:\\\\.|[^\\\\\"])*\""),
    std::regex("[^\\s\\[\\]{}('\"`,;)]+"),
};

int dclId = -1;

std::vector<tile_t> dclProtoTile;
std::vector<LclAlias_t> LclCom;

class Tokeniser
{
public:
    Tokeniser(const String& input);

    String peek() const {
        ASSERT(!eof(), "Tokeniser reading past EOF in peek\n");
        return m_token;
    }

    String next() {
        ASSERT(!eof(), "Tokeniser reading past EOF in next\n");
        String ret = peek();
        nextToken();
        return ret;
    }

    bool eof() const {
        return m_iter == m_end;
    }

private:
    void skipWhitespace();
    void nextToken();
    bool matchRegex(const std::regex& regex);

    typedef String::const_iterator StringIter;

    String      m_token;
    StringIter  m_iter;
    StringIter  m_end;
};

Tokeniser::Tokeniser(const String& input)
    : m_iter(input.begin())
    , m_end(input.end())
{
    nextToken();
}

bool Tokeniser::matchRegex(const std::regex& regex)
{
    if (eof()) {
        return false;
    }

    std::smatch match;
    auto flags = std::regex_constants::match_continuous;
    if (!std::regex_search(m_iter, m_end, match, regex, flags)) {
        return false;
    }

    ASSERT(match.size() == 1, "Should only have one submatch\n");
    ASSERT(match.position(0) == 0, "Need to match first character\n");
    ASSERT(match.length(0) > 0, "Need to match a non-empty string\n");

    m_token = match.str(0);
    return true;
}

void Tokeniser::nextToken()
{
    m_iter += m_token.size();

    skipWhitespace();
    if (eof()) {
        return;
    }

    for (const auto& it : tokenRegexes) {
        if (matchRegex(it)) {
            return;
        }
    }

    String mismatch(m_iter, m_end);
    if (!mismatch.empty() && mismatch[0] == '"') {
        LCL_FAIL("expected '\"', got EOF");
    } else {
        LCL_FAIL("unexpected '%s'", mismatch.c_str());
    }
}

void Tokeniser::skipWhitespace()
{
    while (matchRegex(whitespaceRegex)) {
        m_iter += m_token.size();
    }
}

static lclValuePtr readAtom(Tokeniser& tokeniser);
static lclValuePtr readForm(Tokeniser& tokeniser);
static void readList(Tokeniser& tokeniser, lclValueVec* items, const String& end);
static lclValuePtr processMacro(Tokeniser& tokeniser, const String& symbol);

lclValuePtr readStr(const String& input)
{
    Tokeniser tokeniser(input);
    if (tokeniser.eof()) {
        throw lclEmptyInputException();
    }
    return readForm(tokeniser);
}

static void readTile(Tokeniser& tokeniser, tile_t& tile);
static void copyTile(const tile_t &a, tile_t &b);
static bool ends_with(const std::string& str, const std::string& suffix);
static bool isLclAlias(const String& alias);
static String lclCom(const String& alias);
static bool getDclBool(const String& str);
static bool isdclAttribute(const String& str);
static pos_t getDclPos(const String& str);
static tile_id_t getDclId(const String& str);
static int getDclColor(const String& str);
static lclValuePtr readDclFile(Tokeniser& tokeniser, bool start = false, bool parent = false);
static lclValuePtr addTile(tile_t tile);

#include <filesystem>
#include <set>

static String preprocessDclIncludes(const std::filesystem::path& filePath, std::set<std::string>& visited)
{
    std::error_code ec;
    auto canon = std::filesystem::weakly_canonical(filePath, ec).string();
    if (visited.count(canon)) {
        return String();
    }
    visited.insert(canon);

    std::ifstream file(filePath, std::ios::in | std::ios::binary);
    if (file.fail()) {
        return String();
    }

    String raw((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    String result;
    result.reserve(raw.size());

    std::istringstream stream(raw);
    String line;
    static const std::regex incRegex(R"~(^\s*@include\s+"([^"]+)")~");

    while (std::getline(stream, line)) {
        std::smatch match;
        if (std::regex_search(line, match, incRegex)) {
            std::filesystem::path incPath = filePath.parent_path() / match[1].str();
            result += preprocessDclIncludes(incPath, visited);
            result += "\n";
        } else {
            result += line;
            result += "\n";
        }
    }
    return result;
}

lclValuePtr loadDcl(const String& path)
{
    std::error_code ec;
    LCL_CHECK(std::filesystem::exists(path, ec), "Cannot open DCL file: %s", path.c_str());

    std::set<std::string> visited;
    String data = preprocessDclIncludes(std::filesystem::path(path), visited);
    data += "}"; // closing virtual container

    Tokeniser tokeniser(data);
    if (tokeniser.eof()) {
        throw lclEmptyInputException();
    }
    return readDclFile(tokeniser, true, false);
}

static lclValuePtr readForm(Tokeniser& tokeniser)
{
    LCL_CHECK(!tokeniser.eof(), "expected form, got EOF");
    String token = tokeniser.peek();

    LCL_CHECK(!std::regex_match(token, closeRegex), "unexpected '%s'", token.c_str());

    if (token == "(") {
        tokeniser.next();
        std::unique_ptr<lclValueVec> items(new lclValueVec);
        readList(tokeniser, items.get(), ")");
        return lcl::list(items.release());
    }
    if (token == "[") {
        tokeniser.next();
        std::unique_ptr<lclValueVec> items(new lclValueVec);
        readList(tokeniser, items.get(), "]");
        return lcl::vector(items.release());
    }
    if (token == "{") {
        tokeniser.next();
        lclValueVec items;
        readList(tokeniser, &items, "}");
        return lcl::hash(items.begin(), items.end(), false);
    }

    if (isLclAlias(token)) {
        tokeniser.next(); // Konsumiere Alias-Token sauber
        String com = lclCom(token);
        std::unique_ptr<lclValueVec> items(new lclValueVec);
        items->push_back(lcl::symbol(com));
        return lcl::list(items.release());
    }

    return readAtom(tokeniser);
}

static lclValuePtr readAtom(Tokeniser& tokeniser)
{
    struct ReaderMacro {
        const char* token;
        const char* symbol;
    };
    static const ReaderMacro macroTable[] = {
        { "@",   "deref" },
        { "`",   "quasiquote" },
        { "'",   "quote" },
        { "~@",  "splice-unquote" },
        { "~",   "unquote" },
    };

    struct Constant {
        const char* token;
        lclValuePtr value;
    };
    static const Constant constantTable[] = {
        { "false",  lcl::falseValue()  },
        { "nil",    lcl::nilValue()    },
        { "true",   lcl::trueValue()   },
        { "T",      lcl::trueValue()   },
        { "pi",     lcl::piValue()     },
        { "!false", lcl::falseValue()  },
        { "!nil",   lcl::nilValue()    },
        { "!true",  lcl::trueValue()   },
        { "!T",     lcl::trueValue()   },
        { "!pi",    lcl::piValue()     },
        { "ATOM",   lcl::typeAtom()    },
        { "FILE",   lcl::typeFile()    },
        { "INT",    lcl::typeInteger() },
        { "LIST",   lcl::typeList()    },
        { "REAL",   lcl::typeReal()    },
        { "STR",    lcl::typeString()  },
        { "VEC",    lcl::typeVector()  },
        { "KEYW",   lcl::typeKeword()  },
        { "ENAME",  lcl::typeEname()   }
    };

    String token = tokeniser.next();
    if (token[0] == '"') {
        return lcl::string(unescape(token));
    }
    if (token[0] == ':') {
        return lcl::keyword(token);
    }
    if (token == "^") {
        lclValuePtr meta = readForm(tokeniser);
        lclValuePtr value = readForm(tokeniser);
        return lcl::list(lcl::symbol("with-meta"), value, meta);
    }

    for (const auto& constant : constantTable) {
        if (token == constant.token) {
            return constant.value;
        }
    }
    for (const auto& macro : macroTable) {
        if (token == macro.token) {
            return processMacro(tokeniser, macro.symbol);
        }
    }
    if (std::regex_match(token, intRegex)) {
        return lcl::integer(token);
    }
    if (std::regex_match(token, floatRegex)) {
        return lcl::ldouble(token);
    }
    if (token[0] == '!') {
        return lcl::symbol(token.substr(1));
    }

    return lcl::symbol(token);
}

static void readList(Tokeniser& tokeniser, lclValueVec* items, const String& end)
{
    while (true) {
        LCL_CHECK(!tokeniser.eof(), "expected '%s', got EOF", end.c_str());
        if (tokeniser.peek() == end) {
            tokeniser.next();
            return;
        }
        items->push_back(readForm(tokeniser));
    }
}

static lclValuePtr processMacro(Tokeniser& tokeniser, const String& symbol)
{
    return lcl::list(lcl::symbol(symbol), readForm(tokeniser));
}

static bool isLclAlias(const String& alias)
{
    for (const auto& com : LclCom) {
        if (com.alias == alias) {
            return true;
        }
    }
    return false;
}

static String lclCom(const String& alias)
{
    for (const auto& com : LclCom) {
        if (com.alias == alias) {
            return com.command;
        }
    }
    return String("");
}

static lclValuePtr readDclFile(Tokeniser& tokeniser, bool start, bool parent)
{
    LCL_CHECK(!tokeniser.eof(), "expected form, got EOF");
    String token = tokeniser.peek();

    if (start) {
        dclId++;
        tile_t tile;
        tile.name = "#<dcl-tiles>";
        tile.tiles = new lclValueVec;
        readTile(tokeniser, tile);
        return lcl::dclgui(tile);
    }

    if (token == ":") {
        tokeniser.next();
        LCL_CHECK(!tokeniser.eof(), "expected tile name after ':'");
        token = tokeniser.peek();

        for (size_t i = 0; i < dclProtoTile.size(); ++i) {
            if (token == dclProtoTile[i].name) {
                tokeniser.next();
                tile_t tile;
                copyTile(dclProtoTile[i], tile);
                tile.has_parent = parent;
                if (!tokeniser.eof() && tokeniser.peek() == "{") {
                    tokeniser.next();
                }
                readTile(tokeniser, tile);
                return addTile(tile);
            }
        }

        for (const auto& it : dclTile) {
            if (token == it.name || ends_with(token, it.name)) {
                tokeniser.next();
                tile_t tile;
                tile.name = token;
                tile.id = getDclId(it.name);
                tile.has_parent = parent;
                tile.tiles = new lclValueVec;
                if (!tokeniser.eof() && tokeniser.peek() == "{") {
                    tokeniser.next();
                }
                readTile(tokeniser, tile);
                return addTile(tile);
            }
        }
    }

    if (std::regex_match(token, dclRegex)) {
        for (const auto& it : dclTile) {
            if (token == it.name) {
                tile_t tile;
                tile.name = token;
                tile.id = getDclId(token);
                tile.has_parent = parent;
                tile.tiles = new lclValueVec(0);
                tokeniser.next();
                return addTile(tile);
            }
        }

        tokeniser.next(); // Name überspringen
        if (!tokeniser.eof() && tokeniser.peek() == ":") {
            tokeniser.next(); // ':' überspringen
        }
        LCL_CHECK(!tokeniser.eof(), "unexpected EOF in DCL definition");

        tile_t tile;
        tile.name = token;
        tile.id = getDclId(tokeniser.peek());
        tile.has_parent = parent;
        tile.tiles = new lclValueVec;
        tokeniser.next(); // Typ-Name überspringen
        readTile(tokeniser, tile);

        for (const auto& it : dclTile) {
            if (ends_with(token, String("_").append(it.name))) {
                dclProtoTile.push_back(tile);
                return nullptr;
            }
        }
        return addTile(tile);
    }

    qDebug() << "[readDclFile] skipping unexpected token:" << token.c_str();
    tokeniser.next();
    return nullptr;
}

static void readTile(Tokeniser& tokeniser, tile_t& tile)
{
    bool parent = (tile.id != DIALOG);
    tile.dialog_Id = dclId;

    while (!tokeniser.eof()) {
        String current = tokeniser.peek();

        if (current == "}") {
            tokeniser.next();
            return;
        }

        if (current == "{") {
            tokeniser.next();
            continue;
        }

        if (current == ":") {
            lclValuePtr child = readDclFile(tokeniser, false, parent);
            if (child) {
                tile.tiles->push_back(child);
            }
            continue;
        }

        if (isdclAttribute(current)) {
            String attrName = tokeniser.next(); // Attributname
            if (!tokeniser.eof() && tokeniser.peek() == "=") {
                tokeniser.next(); // '=' überspringen
            }
            LCL_CHECK(!tokeniser.eof(), "unexpected EOF after attribute '%s'", attrName.c_str());
            String val = tokeniser.next(); // Attributwert konsumieren
            while (!tokeniser.eof() && tokeniser.peek() == "+") {
                tokeniser.next();
                if (!tokeniser.eof() && !tokeniser.peek().empty() && tokeniser.peek().front() == '"') {
                    String nextStr = tokeniser.next();
                    if (val.size() >= 2 && nextStr.size() >= 2) {
                        val = val.substr(0, val.size() - 1) + nextStr.substr(1);
                    }
                }
            }

            switch (getDclAttributeId(attrName)) {
                case ACTION:                tile.action = val; break;
                case ALIGNMENT:             tile.alignment = getDclPos(val); break;
                case ALLOW_ACCEPT:          tile.allow_accept = getDclBool(val); break;
                case ASPECT_RATIO:          tile.aspect_ratio = std::atof(val.c_str()); break;
                case BIG_INCREMENT:         tile.big_increment = std::atoi(val.c_str()); break;
                case CHILDREN_ALIGNMENT:    tile.children_alignment = getDclPos(val); break;
                case CHILDREN_FIXED_HEIGHT: tile.children_fixed_height = getDclBool(val); break;
                case CHILDREN_FIXED_WIDTH:  tile.children_fixed_width = getDclBool(val); break;
                case COLOR: {
                    if (std::regex_match(val, intRegex)) {
                        int c = std::stoi(val);
                        if ((c >= 0 && c < 257) || (c < 0 && c >= -1002)) {
                            tile.color = c;
                        } else {
                            tile.color = 0;
                        }
                    } else {
                        tile.color = getDclColor(val);
                    }
                    break;
                }
                case EDIT_LIMIT:            tile.edit_limit = std::atoi(val.c_str()); break;
                case EDIT_WIDTH:            tile.edit_width = std::atof(val.c_str()); break;
                case FIXED_HEIGHT:          tile.fixed_height = getDclBool(val); break;
                case FIXED_WIDTH:           tile.fixed_width = getDclBool(val); break;
                case FIXED_WIDTH_FONT:      tile.fixed_width_font = getDclBool(val); break;
                case HEIGHT:                tile.height = std::atof(val.c_str()); break;
                case INITIAL_FOCUS:         tile.initial_focus = val; break;
                case IS_BOLD:               tile.is_bold = getDclBool(val); break;
                case IS_CANCEL:             tile.is_cancel = getDclBool(val); break;
                case IS_DEFAULT:            tile.is_default = getDclBool(val); break;
                case IS_ENABLED:            tile.is_enabled = getDclBool(val); break;
                case IS_TAB_STOP:           tile.is_tab_stop = getDclBool(val); break;
                case KEY:                   tile.key = val; break;
                case LABEL:                 tile.label = val; break;
                case LAYOUT:                tile.layout = getDclPos(val); break;
                case LIST:                  tile.list = val; break;
                case MAX_VALUE:             tile.max_value = std::atoi(val.c_str()); break;
                case MIN_VALUE:             tile.min_value = std::atoi(val.c_str()); break;
                case MNEMONIC:              tile.mnemonic = val; break;
                case MULTIPLE_SELECT:       tile.multiple_select = getDclBool(val); break;
                case PASSWORD_CHAR:         tile.password_char = val; break;
                case SMALL_INCREMENT:       tile.small_increment = std::atoi(val.c_str()); break;
                case TABS:                  tile.tabs = val; break;
                case TAB_TRUNCATE:          tile.tab_truncate = getDclBool(val); break;
                case VALUE:                 tile.value = val; break;
                case WIDTH:                 tile.width = std::atof(val.c_str()); break;
                default:                    break;
            }
            continue;
        }

        if (std::regex_match(current, dclRegex)) {
            lclValuePtr result = readDclFile(tokeniser, false, parent);
            if (result) {
                tile.tiles->push_back(result);
            }
            continue;
        }

        // Sicherheitsnetz: unbekannte Tokens (z.B. ';') überspringen statt Endlosschleife
        tokeniser.next();
    }
}

static bool ends_with(const std::string& str, const std::string& suffix)
{
    return str.size() >= suffix.size() && str.compare(str.size() - suffix.size(), suffix.size(), suffix) == 0;
}

static tile_id_t getDclId(const String& str)
{
    for (int i = 0; i < MAX_DCL_TILES; i++) {
        if (str == dclTile[i].name) {
            return dclTile[i].id;
        }
    }
    return NONE;
}

static bool isdclAttribute(const String& str)
{
    for (int i = 0; i < MAX_DCL_ATTR; i++) {
        if (str == dclAttribute[i].name) {
            return true;
        }
    }
    return false;
}

static pos_t getDclPos(const String& str)
{
    for (int i = 0; i < MAX_DCL_POS; i++) {
        if (str == dclPosition[i].name) {
            return dclPosition[i].pos;
        }
    }
    return NOPOS;
}

static int getDclColor(const String& str)
{
    for (int i = 0; i < MAX_DCL_COLOR; i++) {
        if (str == dclColor[i].name) {
            return dclColor[i].color;
        }
    }
    return WHITE;
}

static bool getDclBool(const String& str)
{
    return str == "true";
}

static void copyTile(const tile_t &a, tile_t &b)
{
    b = a;
    b.tiles = new lclValueVec(a.tiles->size());
    std::copy(a.tiles->begin(), a.tiles->end(), b.tiles->begin());
}

static lclValuePtr addTile(tile_t tile)
{
    switch (tile.id) {
        case BOXED_COLUMN:
        case BOXED_RADIO_COLUMN:     return lcl::boxedcolumn(tile);
        case BOXED_ROW:
        case BOXED_RADIO_ROW:        return lcl::boxedrow(tile);
        case BUTTON:                 return lcl::button(tile);
        case COLUMN:
        case PARAGRAPH:
        case RADIO_COLUMN:           return lcl::column(tile);
        case DIALOG:                 return lcl::dialog(tile);
        case EDIT_BOX:               return lcl::edit(tile);
        case LIST_BOX:               return lcl::listbox(tile);
        case ERRTILE:
            tile.key = "\"error\"";
            return lcl::label(tile);
        case IMAGE:                  return lcl::image(tile);
        case IMAGE_BUTTON:           return lcl::imagebutton(tile);
        case OK_CANCEL:
            tile.dialog_Id = dclId;
            return lcl::okcancel(tile);
        case OK_CANCEL_HELP:
            tile.dialog_Id = dclId;
            return lcl::okcancelhelp(tile);
        case OK_CANCEL_HELP_ERRTILE:
            tile.key = "\"error\"";
            tile.dialog_Id = dclId;
            return lcl::okcancelhelperrtile(tile);
        case OK_CANCEL_HELP_INFO:
            tile.dialog_Id = dclId;
            return lcl::okcancelhelpinfo(tile);
        case OK_ONLY:
            tile.key = "\"accept\"";
            tile.label = qUtf8Printable(QObject::tr("\"&Ok\""));
            tile.width = 8.0;
            tile.dialog_Id = dclId;
            return lcl::button(tile);
        case POPUP_LIST:             return lcl::popuplist(tile);
        case RADIO_BUTTON:           return lcl::radiobutton(tile);
        case ROW:
        case RADIO_ROW:
        case CONCATENATION:          return lcl::row(tile);
        case REGISTER:               return lcl::tabwidget(tile);
        case SCROLL:                 return lcl::scroll(tile);
        case DIAL:                   return lcl::dial(tile);
        case SLIDER:                 return lcl::slider(tile);
        case SPACER:                 return lcl::spacer(tile);
        case SPACER_0:
            tile.dialog_Id = dclId;
            return lcl::spacer(tile);
        case SPACER_1:
            tile.width = 1;
            tile.height = 1;
            tile.dialog_Id = dclId;
            return lcl::spacer(tile);
        case TAB:                    return lcl::widget(tile);
        case TEXT:
        case TEXT_PART:              return lcl::label(tile);
        case TOGGLE:                 return lcl::toggle(tile);
        default:                     return lcl::dclgui(tile);
    }
}

#endif // DEVELOPER
