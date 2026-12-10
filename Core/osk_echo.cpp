/*
 * osk_echo.cpp — universal PPSSPP OSK input-echo engine (see osk_echo.h).
 *
 * Key tables are verbatim PPSSPP oskKeys (src/ppsspp
 * Core/Dialog/PSPOskConstants.cpp, unchanged in v2.0), one string per row.
 * Cursor arithmetic mirrors PSPOskDialog::Update: left/right wrap within the
 * row, up/down wrap modulo the layout's cell count; Select, L and R keep the
 * row and column, clamped to the new layout.
 */
#include "osk_echo.h"

#include <stdio.h>
#include <string.h>

namespace oga {

namespace {

struct Grid { int cols, rows; const char* row[6]; };

// Indexed by OskLayout. A row shorter than its layout's width leaves its last
// cells empty (Latin Uppercase's bottom row has 11 keys).
const Grid kGrids[] = {
    { 12, 5, { u8"1234567890-+", u8"qwertyuiop[]", u8"asdfghjkl;@~", u8"zxcvbnm,./?\\",
               u8"=<>'€¥&§£*()" } },
    // NOT a case transform of Lower: the symbols shift too.
    { 12, 5, { u8"!@#$%^&*()_+", u8"QWERTYUIOP{}", u8"ASDFGHJKL:\"`", u8"ZXCVBNM<>/?|",
               u8"=<>'€¥&§-[]" } },
    { 13, 6, { u8"あかさたなはまやらわぁゃっ", u8"いきしちにひみ　り　ぃ　　", u8"うくすつぬふむゆるをぅゅ゛",
               u8"えけせてねへめ　れ　ぇ　゜", u8"おこそとのほもよろんぉょー", u8"・。、「」『』〜     " } },
    { 13, 6, { u8"アカサタナハマヤラワァャッ", u8"イキシチニヒミ　リ　ィ　　", u8"ウクスツヌフムユルヲゥュ゛",
               u8"エケセテネヘメ　レ　ェ　゜", u8"オコソトノホモヨロンォョー", u8"・。、「」『』〜     " } },
    { 12, 5, { u8"1234567890-+", u8"ㅃㅉㄸㄲㅆ!@#$%^&", u8"ㅂㅈㄷㄱㅅㅛㅕㅑㅐㅔ[]", u8"ㅁㄴㅇㄹㅎㅗㅓㅏㅣ;@~",
               u8"ㅋㅌㅊㅍㅠㅜㅡ<>/?|" } },
    { 12, 4, { u8"1234567890-+", u8"йцукенгшщзхъ", u8"фывапролджэё", u8"ячсмитьбю/?|" } },
    { 12, 4, { u8"!@#$%^&*()_+", u8"ЙЦУКЕНГШЩЗХЪ", u8"ФЫВАПРОЛДЖЭЁ", u8"ЯЧСМИТЬБЮ/?|" } },
    { 12, 4, { u8"１２３４５６７８９０－＋", u8"ｑｗｅｒｔｙｕｉｏｐ［］", u8"ａｓｄｆｇｈｊｋｌ；＠～",
               u8"ｚｘｃｖｂｎｍ，．／？￥￥" } },
    { 12, 4, { u8"！＠＃＄％＾＆＊（）＿＋", u8"ＱＷＥＲＴＹＵＩＯＰ｛｝", u8"ＡＳＤＦＧＨＪＫＬ：￥”‘",
               u8"ＺＸＣＶＢＮＭ＜＞／？｜" } },
};
const int kLayouts = (int) (sizeof kGrids / sizeof kGrids[0]);

// PPSSPP OskKeyboardCases: each language's lower and upper layout.
const OskLayout kCases[5][2] = {
    { OskLayout::LatinLower, OskLayout::LatinUpper },
    { OskLayout::Hiragana, OskLayout::Katakana },
    { OskLayout::Korean, OskLayout::Korean },
    { OskLayout::RussianLower, OskLayout::RussianUpper },
    { OskLayout::FullLower, OskLayout::FullUpper },
};

// PPSSPP allowedInputFlagsMap and defaultInputFlagsMap (PSP_UTILITY_OSK_INPUTTYPE_* bits).
const int kAllowed[9] = { 0x1 | 0x2 | 0x4 | 0x8, 0x4 | 0x8 | 0x2, 0x1000, 0x4000 | 0x2000, 0x40000,
                          0x10000 | 0x20000, 0x10000 | 0x20000, 0x400 | 0x800 | 0x200 | 0x100, 0x400 | 0x800 | 0x200 };
const int kDefault[9] = { 0x4 | 0x2 | 0x1, 0x8 | 0x2, 0x1000, 0x4000 | 0x2000, 0x40000,
                          0x10000, 0x20000, 0x400 | 0x200 | 0x100, 0x800 | 0x200 };

int Utf8Len(unsigned char ch)
{
    return (ch < 0x80) ? 1 : ((ch & 0xE0) == 0xC0) ? 2 : ((ch & 0xF0) == 0xE0) ? 3 : 4;
}

unsigned Decode(const char* s, int* len)
{
    const unsigned char* p = (const unsigned char*) s;
    int n = Utf8Len(p[0]);
    unsigned c = (n == 1) ? p[0] : (n == 2) ? (p[0] & 0x1Fu) : (n == 3) ? (p[0] & 0x0Fu) : (p[0] & 0x07u);
    for (int k = 1; k < n; k++) {
        if ((p[k] & 0xC0) != 0x80) { *len = 1; return 0xFFFDu; }
        c = (c << 6) | (p[k] & 0x3Fu);
    }
    *len = n;
    return c;
}

// PPSSPP FindValidKeyboard: from lang (and its lower layout), step in direction
// (0 = the opening default) until a layout the field allows.
void FindValid(int inputType, int direction, OskLanguage& lang, OskLayout& disp)
{
    if (inputType == 0) return;
    OskLanguage origLang = lang;
    OskLayout origDisp = disp;
    const int* match = kAllowed;
    if (direction == 0) { direction = 1; match = kDefault; }
    int tries = 5 * 2;
    while (!(inputType & match[(int) disp]) && tries > 0) {
        if ((--tries % 2) == 0) {
            lang = (OskLanguage) ((5 + (int) lang + direction) % 5);
            disp = kCases[(int) lang][0];
        } else {
            disp = kCases[(int) lang][1];
        }
    }
    if (tries == 0) { lang = origLang; disp = origDisp; }
}

}  // namespace

int OskEcho::colsOf(OskLayout layout)
{
    int l = (int) layout;
    return (l >= 0 && l < kLayouts) ? kGrids[l].cols : kCols;
}

int OskEcho::rowsOf(OskLayout layout)
{
    int l = (int) layout;
    return (l >= 0 && l < kLayouts) ? kGrids[l].rows : kRows;
}

OskLayout OskEcho::partner(OskLayout layout)
{
    for (const auto& c : kCases) {
        if (c[0] == layout) return c[1];
        if (c[1] == layout) return c[0];
    }
    return layout;
}

const char* OskEcho::keyAt(OskLayout layout, int i)
{
    int l = (int) layout;
    if (l < 0 || l >= kLayouts) return "";
    const Grid& g = kGrids[l];
    if (i < 0 || i >= g.cols * g.rows) return "";
    const char* p = g.row[i / g.cols];
    for (int c = 0; c < i % g.cols; c++) {
        if (!*p) return "";
        p += Utf8Len((unsigned char) *p);
    }
    if (!*p) return "";
    // A per-call rotating buffer (the adapter copies it into its speech line
    // before the next call; tests copy too).
    static char bufs[4][8];
    static int slot = 0;
    char* out = bufs[slot++ % 4];
    int len = Utf8Len((unsigned char) *p);
    for (int k = 0; k < len; k++) out[k] = p[k];
    out[len] = '\0';
    return out;
}

const char* OskEcho::languageName(OskLanguage lang)
{
    static const char* const names[5] = { "English", "Japanese", "Korean", "Russian", "English Full-width" };
    int l = (int) lang;
    return (l >= 0 && l < 5) ? names[l] : "";
}

const char* OskEcho::caseName(OskLayout layout)
{
    switch (layout) {
        case OskLayout::LatinLower: case OskLayout::RussianLower: case OskLayout::FullLower: return "lowercase";
        case OskLayout::LatinUpper: case OskLayout::RussianUpper: case OskLayout::FullUpper: return "uppercase";
        case OskLayout::Hiragana: return "hiragana";
        case OskLayout::Katakana: return "katakana";
        default: return "";
    }
}

// Hepburn names for U+3041..U+3096; katakana sit 0x60 above.
static const char* const kKana[86] = {
    "small a", "a", "small i", "i", "small u", "u", "small e", "e", "small o", "o",
    "ka", "ga", "ki", "gi", "ku", "gu", "ke", "ge", "ko", "go",
    "sa", "za", "shi", "ji", "su", "zu", "se", "ze", "so", "zo",
    "ta", "da", "chi", "dji", "small tsu", "tsu", "dzu", "te", "de", "to", "do",
    "na", "ni", "nu", "ne", "no",
    "ha", "ba", "pa", "hi", "bi", "pi", "fu", "bu", "pu", "he", "be", "pe", "ho", "bo", "po",
    "ma", "mi", "mu", "me", "mo",
    "small ya", "ya", "small yu", "yu", "small yo", "yo",
    "ra", "ri", "ru", "re", "ro",
    "small wa", "wa", "wi", "we", "wo", "n", "vu", "small ka", "small ke",
};
// Russian letter names for U+0430..U+044F; capitals sit 0x20 below.
static const char* const kCyr[32] = {
    "a", "be", "ve", "ge", "de", "ye", "zhe", "ze", "i", "short i", "ka", "el", "em", "en", "o", "pe",
    "er", "es", "te", "u", "ef", "kha", "tse", "che", "sha", "shcha", "hard sign", "yery", "soft sign", "e", "yu", "ya",
};
static const char* const kCapCyr[33] = {
    "cap a", "cap be", "cap ve", "cap ge", "cap de", "cap ye", "cap zhe", "cap ze", "cap i", "cap short i", "cap ka",
    "cap el", "cap em", "cap en", "cap o", "cap pe", "cap er", "cap es", "cap te", "cap u", "cap ef", "cap kha",
    "cap tse", "cap che", "cap sha", "cap shcha", "cap hard sign", "cap yery", "cap soft sign", "cap e", "cap yu",
    "cap ya", "cap yo",
};
// Hangul compatibility jamo U+3131..U+3163.
static const char* const kJamo[51] = {
    "giyeok", "ssang giyeok", "giyeok siot", "nieun", "nieun jieut", "nieun hieut", "digeut", "ssang digeut",
    "rieul", "rieul giyeok", "rieul mieum", "rieul bieup", "rieul siot", "rieul tieut", "rieul pieup", "rieul hieut",
    "mieum", "bieup", "ssang bieup", "bieup siot", "siot", "ssang siot", "ieung", "jieut", "ssang jieut", "chieut",
    "kieuk", "tieut", "pieup", "hieut",
    "a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo", "u", "wo", "we", "wi", "yu", "eu",
    "ui", "i",
};
// Revised Romanization pieces of a precomposed syllable (U+AC00..U+D7A3).
static const char* const kLead[19] = { "g", "kk", "n", "d", "tt", "r", "m", "b", "pp", "s", "ss", "", "j", "jj", "ch", "k", "t", "p", "h" };
static const char* const kVowel[21] = { "a", "ae", "ya", "yae", "eo", "e", "yeo", "ye", "o", "wa", "wae", "oe", "yo", "u", "wo", "we", "wi", "yu", "eu", "ui", "i" };
static const char* const kTail[28] = { "", "k", "kk", "ks", "n", "nj", "nh", "t", "l", "lk", "lm", "lb", "ls", "lt", "lp", "lh", "m", "p", "ps", "t", "t", "ng", "t", "t", "k", "t", "p", "h" };

const char* OskEcho::romanize(const char* ch)
{
    if (!ch || !*ch) return nullptr;
    int len = 0;
    unsigned c = Decode(ch, &len);
    if (c >= 0x3041u && c <= 0x3096u) return kKana[c - 0x3041u];
    if (c >= 0x30A1u && c <= 0x30F6u) return kKana[c - 0x30A1u];
    if (c >= 0x0430u && c <= 0x044Fu) return kCyr[c - 0x0430u];
    if (c >= 0x0410u && c <= 0x042Fu) return kCapCyr[c - 0x0410u];
    if (c >= 0x3131u && c <= 0x3163u) return kJamo[c - 0x3131u];
    switch (c) {
        case 0x0451u: return "yo";
        case 0x0401u: return kCapCyr[32];
        case 0x309Bu: case 0x3099u: return "dakuten";
        case 0x309Cu: case 0x309Au: return "handakuten";
        case 0x30FCu: return "long vowel";
        case 0x30FBu: return "middle dot";
        case 0x3002u: return "kuten";
        case 0x3001u: return "touten";
        case 0x300Cu: return "left corner bracket";
        case 0x300Du: return "right corner bracket";
        case 0x300Eu: return "left double corner bracket";
        case 0x300Fu: return "right double corner bracket";
        case 0x301Cu: return "wave dash";
        case 0x3000u: return "blank";
        default: break;
    }
    if (c >= 0xAC00u && c <= 0xD7A3u) {
        static char buf[4][16];
        static int slot = 0;
        char* out = buf[slot++ % 4];
        unsigned s = c - 0xAC00u;
        snprintf(out, 16, "%s%s%s", kLead[s / 588u], kVowel[(s % 588u) / 28u], kTail[s % 28u]);
        return out;
    }
    return nullptr;
}

std::string OskEcho::fold(const char* ch)
{
    if (!ch || !*ch) return "";
    int len = 0;
    unsigned c = Decode(ch, &len);
    if (c >= 0xFF01u && c <= 0xFF5Eu) return std::string(1, (char) (c - 0xFEE0u));
    if (c == 0xFFE5u) return u8"¥";
    if (c == 0x201Du) return "\"";
    if (c == 0x2018u) return "`";
    return std::string(ch, (size_t) len);
}

std::string OskEcho::label(const char* ch)
{
    const char* r = romanize(ch);
    return r ? std::string(r) : fold(ch);
}

std::string OskEcho::spell(const std::string& utf8)
{
    std::string out;
    for (size_t i = 0; i < utf8.size();) {
        unsigned char ch = (unsigned char) utf8[i];
        int len = (ch < 0x80) ? 1 : ((ch & 0xE0) == 0xC0) ? 2
            : ((ch & 0xF0) == 0xE0)                       ? 3
                                                          : 4;
        if (!out.empty()) out += ' ';
        out += label(utf8.substr(i, (size_t) len).c_str());
        i += (size_t) len;
    }
    return out;
}

int OskEcho::charCount(const std::string& utf8)
{
    int n = 0;
    for (size_t i = 0; i < utf8.size();) {
        unsigned char ch = (unsigned char) utf8[i];
        i += (size_t) ((ch < 0x80) ? 1 : ((ch & 0xE0) == 0xC0) ? 2
            : ((ch & 0xF0) == 0xE0)                             ? 3
                                                                : 4);
        n++;
    }
    return n;
}

void OskEcho::reset()
{
    live = false;
    idx = 0;
    layout = OskLayout::LatinLower;
    lang = OskLanguage::English;
}

std::string OskEcho::enter()
{
    live = true;
    idx = 0;
    lang = OskLanguage::English;
    layout = OskLayout::LatinLower;
    FindValid(inputType, 0, lang, layout);
    text.clear();
    return "Type your name.";
}

void OskEcho::seed(const std::string& t) { text = t; }
void OskEcho::resync(const std::string& t) { text = t; }

std::string OskEcho::keySpeech() const
{
    char line[64];
    snprintf(line, sizeof(line), "%s. Row %d of %d. Column %d of %d.", label(keyAt(layout, idx)).c_str(),
             idx / cols() + 1, rows(), idx % cols() + 1, cols());
    return line;
}

std::string OskEcho::nameSpeech() const
{
    if (text.empty()) return "Name empty.";
    return "Name " + spell(text) + ".";
}

std::string OskEcho::moveUp()
{
    idx = (idx - cols() + count()) % count();
    return keySpeech();
}

std::string OskEcho::moveDown()
{
    idx = (idx + cols()) % count();
    return keySpeech();
}

std::string OskEcho::moveLeft()
{
    int col = idx % cols();
    idx = (col == 0) ? idx + cols() - 1 : idx - 1;
    return keySpeech();
}

std::string OskEcho::moveRight()
{
    int col = idx % cols();
    idx = (col == cols() - 1) ? idx - (cols() - 1) : idx + 1;
    return keySpeech();
}

std::string OskEcho::type()
{
    if (charCount(text) >= maxChars) return "Full. " + nameSpeech();
    const char* k = keyAt(layout, idx);
    text += k;
    return label(k) + ". " + nameSpeech();
}

std::string OskEcho::erase()
{
    if (text.empty()) return "Name empty.";
    // Drop the last UTF-8 code point and report it.
    size_t end = text.size();
    size_t start = end - 1;
    while (start > 0 && ((unsigned char) text[start] & 0xC0) == 0x80) start--;
    std::string dropped = text.substr(start, end - start);
    text.erase(start);
    return "Deleted " + label(dropped.c_str()) + ". " + nameSpeech();
}

std::string OskEcho::space()
{
    if (charCount(text) >= maxChars) return "Full. " + nameSpeech();
    text += ' ';
    return "Space. " + nameSpeech();
}

// The row and column survive a change of layout, clamped to its size (PPSSPP
// keeps selectedRow and selectedExtra).
static int Clamp(int idx, int oldCols, OskLayout to)
{
    int row = idx / oldCols, col = idx % oldCols;
    int cols = OskEcho::colsOf(to), rows = OskEcho::rowsOf(to);
    if (row >= rows) row = rows - 1;
    if (col >= cols) col = cols - 1;
    return row * cols + col;
}

std::string OskEcho::shift()
{
    // PPSSPP IsKeyboardShiftValid: the other case must be allowed. Korean's
    // "other case" is itself, so Select changes nothing there.
    OskLayout to = partner(layout);
    if (inputType == 0 || (inputType & kAllowed[(int) to]) != 0) {
        idx = Clamp(idx, cols(), to);
        layout = to;
    }
    if (layout == OskLayout::Korean) return "No shift.";
    std::string c = caseName(layout);
    if (!c.empty()) c[0] = (char) (c[0] - 'a' + 'A');
    return c + ".";
}

static std::string LanguageLine(const OskEcho& e)
{
    std::string line = OskEcho::languageName(e.lang);
    if (e.layout == OskLayout::Hiragana || e.layout == OskLayout::Katakana)
        line += std::string(", ") + OskEcho::caseName(e.layout);
    return line + ".";
}

std::string OskEcho::nextLanguage()
{
    int oldCols = cols();
    lang = (OskLanguage) (((int) lang + 1) % 5);
    layout = kCases[(int) lang][0];
    FindValid(inputType, 1, lang, layout);
    idx = Clamp(idx, oldCols, layout);
    return LanguageLine(*this);
}

std::string OskEcho::prevLanguage()
{
    int oldCols = cols();
    lang = (OskLanguage) (((int) lang + 4) % 5);
    layout = kCases[(int) lang][0];
    FindValid(inputType, -1, lang, layout);
    idx = Clamp(idx, oldCols, layout);
    return LanguageLine(*this);
}

std::string OskEcho::where()
{
    return nameSpeech() + " On " + label(keyAt(layout, idx)) + ".";
}

std::string OskEcho::exitLine() { return nameSpeech(); }

}  // namespace oga
