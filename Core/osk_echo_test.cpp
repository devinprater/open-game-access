/*
 * osk_echo_test.cpp — host unit test for the universal PPSSPP OSK echo engine.
 *
 * Pure logic (no emulator, no RAM): cursor arithmetic must match the verified
 * PPSSPP selectedChar model (docs/research/dissidia-name-entry.md §OSK), and
 * every speech line must match the reader proposal word-for-word.
 */
#include "osk_echo.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond, msg) do { \
    if (!(cond)) { printf("FAIL: %s (line %d)\n", msg, __LINE__); failures++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)
#define CHECKSTR(got, want, msg) do { \
    std::string g__ = (got); std::string w__ = (want); \
    if (g__ != w__) { printf("FAIL: %s\n  got  [%s]\n  want [%s] (line %d)\n", \
        msg, g__.c_str(), w__.c_str(), __LINE__); failures++; } \
    else { printf("ok: %s\n", msg); } \
} while (0)

int main(void)
{
    using oga::OskEcho;
    using oga::OskLayout;
    using oga::OskLanguage;

    // Tables: spot-check every row of both layouts (verbatim PPSSPP oskKeys).
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 0), "1"), "lower[0]=1");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 11), "+"), "lower[11]=+");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 12), "q"), "lower[12]=q");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 23), "]"), "lower[23]=]");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 24), "a"), "lower[24]=a");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 36), "z"), "lower[36]=z");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 48), "="), "lower[48]===");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 59), ")"), "lower[59]=)");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 52), "\u20AC"), "lower[52]=euro");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 0), "!"), "upper[0]=!");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 11), "+"), "upper[11]=+");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 12), "Q"), "upper[12]=Q");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 23), "}"), "upper[23]=}");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 33), ":"), "upper[33]=colon");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 34), "\""), "upper[34]=dquote");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 47), "|"), "upper[47]=pipe");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 56), "-"), "upper[56]=dash");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 57), "["), "upper[57]=lbracket");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, 60), ""), "oob empty");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinLower, -1), ""), "neg empty");

    // Cursor walk: the verified live walk (Left 0->11, Right 11->0,
    // Down 0->12, Up 12->0, Down 11->23).
    {
        OskEcho e;
        CHECKSTR(e.enter(), "Type your name.", "enter line");
        CHECK(e.live && e.idx == 0, "enter homes cursor");
        CHECKSTR(e.moveLeft(), "+. Row 1 of 5. Column 12 of 12.", "left wraps 0->11");
        CHECKSTR(e.moveRight(), "1. Row 1 of 5. Column 1 of 12.", "right wraps 11->0");
        CHECKSTR(e.moveDown(), "q. Row 2 of 5. Column 1 of 12.", "down 0->12");
        CHECKSTR(e.moveUp(), "1. Row 1 of 5. Column 1 of 12.", "up 12->0");
        CHECK(e.idx == 0, "back home");
    }
    // Mod-60 vertical wrap at the far end.
    {
        OskEcho e;
        e.enter();
        e.moveLeft();  // 11
        CHECKSTR(e.moveDown(), "]. Row 2 of 5. Column 12 of 12.", "down 11->23");
        CHECKSTR(e.moveUp(), "+. Row 1 of 5. Column 12 of 12.", "up 23->11");
        e.idx = 59;
        CHECKSTR(e.moveDown(), "+. Row 1 of 5. Column 12 of 12.", "down 59->11 mod60");
        e.idx = 0;
        CHECKSTR(e.moveUp(), "=. Row 5 of 5. Column 1 of 12.", "up 0->48");
    }
    // Typing, delete, space, cap.
    {
        OskEcho e;
        e.enter();
        e.seed("PPSSPP");
        CHECKSTR(e.type(), "1. Name P P S S P P 1.", "type appends + spells");
        CHECKSTR(e.type(), "1. Name P P S S P P 1 1.", "type again");
        CHECKSTR(e.erase(), "Deleted 1. Name P P S S P P 1.", "delete drops + names char");
        CHECKSTR(e.space(), "Space. Name P P S S P P 1  .", "space appends");
        CHECKSTR(e.erase(), "Deleted  . Name P P S S P P 1.", "delete drops space");
        e.maxChars = 7;
        CHECKSTR(e.type(), "Full. Name P P S S P P 1.", "cap refuses + says full");
        e.resync("AB");
        CHECKSTR(e.where(), "Name A B. On 1.", "resync + where");
    }
    // Empty-buffer paths.
    {
        OskEcho e;
        e.enter();
        CHECKSTR(e.erase(), "Name empty.", "delete on empty");
        CHECKSTR(e.where(), "Name empty. On 1.", "where on empty");
        CHECKSTR(e.exitLine(), "Name empty.", "exit on empty");
    }
    // Shift toggles the case table (symbols shift too, per PPSSPP).
    {
        OskEcho e;
        e.enter();
        CHECKSTR(e.shift(), "Uppercase.", "shift up line");
        CHECKSTR(e.moveRight(), "@. Row 1 of 5. Column 2 of 12.", "upper[1]=@");
        CHECKSTR(e.shift(), "Lowercase.", "shift down line");
        CHECKSTR(e.moveLeft(), "1. Row 1 of 5. Column 1 of 12.", "lower again after left");
    }
    // The other keyboards, checked cell by cell against PPSSPP oskKeys.
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 58), "]"), "upper[58]=rbracket");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::LatinUpper, 59), ""), "upper[59] empty (11-key row)");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 0), "\u3042"), "hiragana[0]=a");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 12), "\u3063"), "hiragana[12]=small tsu");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 13), "\u3044"), "hiragana[13]=i (13 columns)");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 20), "\u3000"), "hiragana[20]=blank");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 38), "\u309B"), "hiragana[38]=dakuten");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 65), "\u30FB"), "hiragana[65]=middle dot");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 77), " "), "hiragana[77]=space cell");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Hiragana, 78), ""), "hiragana oob");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Katakana, 1), "\u30AB"), "katakana[1]=ka");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Korean, 12), "\u3143"), "korean[12]=ssang bieup");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::Korean, 59), "|"), "korean[59]=pipe");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::RussianLower, 12), "\u0439"), "russian[12]=short i");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::RussianLower, 47), "|"), "russian[47]=pipe");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::RussianLower, 48), ""), "russian oob (4 rows)");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::RussianUpper, 35), "\u0401"), "russian upper[35]=YO");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::FullLower, 0), "\uFF11"), "full[0]=1");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::FullLower, 47), "\uFFE5"), "full[47]=yen");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::FullUpper, 34), "\uFFE5"), "full upper[34]=yen");
    CHECK(!strcmp(OskEcho::keyAt(OskLayout::FullUpper, 35), "\u201D"), "full upper[35]=quote (13th cell unseen)");
    CHECK(OskEcho::colsOf(OskLayout::Hiragana) == 13 && OskEcho::rowsOf(OskLayout::Hiragana) == 6, "kana 13x6");
    CHECK(OskEcho::colsOf(OskLayout::FullUpper) == 12 && OskEcho::rowsOf(OskLayout::FullUpper) == 4, "full 12x4");
    CHECK(OskEcho::colsOf(OskLayout::Korean) == 12 && OskEcho::rowsOf(OskLayout::Korean) == 5, "korean 12x5");
    CHECK(OskEcho::rowsOf(OskLayout::RussianUpper) == 4, "russian 4 rows");
    // Words for what a voice would garble.
    CHECKSTR(std::string(OskEcho::romanize("\u3064")), "tsu", "romanize tsu");
    CHECKSTR(std::string(OskEcho::romanize("\u30C3")), "small tsu", "romanize katakana small tsu");
    CHECKSTR(std::string(OskEcho::romanize("\u304C")), "ga", "romanize ga");
    CHECKSTR(std::string(OskEcho::romanize("\u3093")), "n", "romanize n");
    CHECKSTR(std::string(OskEcho::romanize("\u30FC")), "long vowel", "romanize long vowel");
    CHECKSTR(std::string(OskEcho::romanize("\u309C")), "handakuten", "romanize handakuten");
    CHECKSTR(std::string(OskEcho::romanize("\u3000")), "blank", "romanize blank");
    CHECKSTR(std::string(OskEcho::romanize("\u044F")), "ya", "romanize ya");
    CHECKSTR(std::string(OskEcho::romanize("\u042C")), "cap soft sign", "romanize cap soft sign");
    CHECKSTR(std::string(OskEcho::romanize("\u0451")), "yo", "romanize yo");
    CHECKSTR(std::string(OskEcho::romanize("\u0401")), "cap yo", "romanize cap yo");
    CHECKSTR(std::string(OskEcho::romanize("\u3131")), "giyeok", "romanize giyeok");
    CHECKSTR(std::string(OskEcho::romanize("\u3163")), "i", "romanize jamo i");
    CHECKSTR(std::string(OskEcho::romanize("\uD55C")), "han", "romanize syllable han");
    CHECKSTR(std::string(OskEcho::romanize("\uAC00")), "ga", "romanize syllable ga");
    CHECK(OskEcho::romanize("a") == nullptr && OskEcho::romanize("\uFF41") == nullptr, "latin not romanized");
    CHECKSTR(OskEcho::fold("\uFF41"), "a", "fold full a");
    CHECKSTR(OskEcho::fold("\uFF3B"), "[", "fold full bracket");
    CHECKSTR(OskEcho::fold("\uFFE5"), "\u00A5", "fold full yen");
    CHECKSTR(OskEcho::fold("\u201D"), "\"", "fold right quote");
    CHECKSTR(OskEcho::fold("q"), "q", "fold leaves latin");
    // R and L walk PPSSPP's language ring, landing on lower case and keeping
    // the row and column, clamped (screens on the disc: R from English shows
    // Japanese, then Korean, Russian, English Full-width, English).
    {
        OskEcho e;
        e.enter();
        e.idx = 59;   // row 5, column 12 in Latin
        CHECKSTR(e.nextLanguage(), "Japanese, hiragana.", "R to Japanese");
        CHECK(e.layout == OskLayout::Hiragana && e.idx == 4 * 13 + 11, "row and column kept in 13 columns");
        CHECKSTR(e.keySpeech(), "small yo. Row 5 of 6. Column 12 of 13.", "kana key line");
        CHECKSTR(e.moveRight(), "long vowel. Row 5 of 6. Column 13 of 13.", "13th column");
        CHECKSTR(e.moveRight(), "o. Row 5 of 6. Column 1 of 13.", "kana row wraps");
        CHECKSTR(e.moveDown(), "middle dot. Row 6 of 6. Column 1 of 13.", "sixth row");
        CHECKSTR(e.moveDown(), "a. Row 1 of 6. Column 1 of 13.", "kana wraps mod 78");
        CHECKSTR(e.shift(), "Katakana.", "select to katakana");
        e.seed("PPSSPP");
        CHECKSTR(e.type(), "a. Name P P S S P P a.", "typed kana spoken as words");
        CHECKSTR(e.erase(), "Deleted a. Name P P S S P P.", "deleted kana spoken as a word");
        CHECKSTR(e.where(), "Name P P S S P P. On a.", "where on a kana key");
        CHECKSTR(e.keySpeech(), "a. Row 1 of 6. Column 1 of 13.", "katakana key");
        e.idx = 77;
        CHECKSTR(e.nextLanguage(), "Korean.", "R to Korean");
        CHECK(e.layout == OskLayout::Korean && e.idx == 59, "clamped to row 5, column 12");
        CHECKSTR(e.shift(), "No shift.", "Korean has no case");
        CHECK(e.layout == OskLayout::Korean && e.idx == 59, "select changes nothing on Korean");
        CHECKSTR(e.nextLanguage(), "Russian.", "R to Russian");
        CHECK(e.layout == OskLayout::RussianLower && e.idx == 47, "clamped to row 4");
        CHECKSTR(e.shift(), "Uppercase.", "russian shift");
        CHECKSTR(e.nextLanguage(), "English Full-width.", "R to full-width, lower again");
        CHECK(e.layout == OskLayout::FullLower && e.idx == 47, "full-width keeps row 4");
        CHECKSTR(e.keySpeech(), "\u00A5. Row 4 of 4. Column 12 of 12.", "full-width key folded");
        CHECKSTR(e.nextLanguage(), "English.", "R back to English");
        CHECK(e.layout == OskLayout::LatinLower && e.idx == 47, "English row 4");
        CHECKSTR(e.prevLanguage(), "English Full-width.", "L wraps back");
        CHECKSTR(e.prevLanguage(), "Russian.", "L to Russian");
        CHECKSTR(e.prevLanguage(), "Korean.", "L to Korean");
        CHECKSTR(e.prevLanguage(), "Japanese, hiragana.", "L to Japanese");
        CHECKSTR(e.prevLanguage(), "English.", "L to English");
        e.nextLanguage();
        e.reset();
        CHECK(e.layout == OskLayout::LatinLower && e.lang == OskLanguage::English && e.idx == 0, "reset homes language");
        e.nextLanguage();
        e.enter();
        CHECK(e.layout == OskLayout::LatinLower && e.lang == OskLanguage::English, "enter homes language");
    }
    // A field that allows only some keyboards skips the rest, as PPSSPP does.
    {
        OskEcho e;
        e.inputType = 0x4 | 0x8 | 0x10000 | 0x20000;   // Latin and Russian cases
        e.enter();
        CHECKSTR(e.nextLanguage(), "Russian.", "R skips Japanese and Korean");
        CHECKSTR(e.nextLanguage(), "English.", "R skips full-width");
        CHECKSTR(e.prevLanguage(), "Russian.", "L skips full-width");
        OskEcho h;
        h.inputType = 0x1000;   // hiragana only: the field opens on it
        h.enter();
        CHECK(h.layout == OskLayout::Hiragana && h.lang == OskLanguage::Japanese, "opens on the allowed keyboard");
        h.idx = 20;
        CHECKSTR(h.shift(), "Hiragana.", "shift refused when katakana is not allowed");
        CHECK(h.layout == OskLayout::Hiragana && h.idx == 20, "refused shift keeps the cursor");
    }
    {
        // Up and Left wrap on the 13-column, 6-row kana grid, not the Latin one.
        OskEcho k;
        k.enter();
        k.nextLanguage();
        k.idx = 0;
        k.moveUp();
        CHECK(k.idx == 5 * 13, "up wraps to row 6 of the kana grid");
        k.idx = 13;
        k.moveLeft();
        CHECK(k.idx == 13 + 12, "left wraps to column 13 of the kana grid");
    }
    // spell/charCount handle multibyte.
    CHECKSTR(OskEcho::spell("a\xE2\x82\xAC"), "a \u20AC", "spell multibyte");
    CHECK(OskEcho::charCount("a\xE2\x82\xAC") == 2, "charCount multibyte");

    if (failures) { printf("%d FAILURES\n", failures); return 1; }
    printf("osk_echo: all pass\n");
    return 0;
}
