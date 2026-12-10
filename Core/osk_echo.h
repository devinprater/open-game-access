/*
 * osk_echo.h — universal PPSSPP on-screen-keyboard input-echo engine.
 *
 * WHY THIS EXISTS (docs/research/dissidia-name-entry.md): every PSP game that
 * needs text entry calls the same system dialog (sceUtilityOsk), which PPSSPP
 * HLEs as one shared dialog (Core/Dialog/PSPOskDialog.*). The highlight cursor
 * (selectedChar) and the typed text (inputChars) live in host-side C++, so no
 * guest-RAM cursor can exist by construction — but the KEY GRID is PPSSPP-fixed
 * per language (PSPOskConstants oskKeys) and the cursor arithmetic is fixed
 * (selectedChar = row*cols+col, left/right wrap in-row, up/down wrap mod 60,
 * verified live). That makes input-echo the one viable reader design for ANY
 * game on this OSK: track the cursor from the D-pad the game also received,
 * mirror the text from Cross/Circle/Square, and ground both against the game's
 * guest outtext buffer (which tracks typing live) after every edit.
 *
 * This engine is game-independent: it holds no Host pointer and reads no RAM.
 * A per-game adapter embeds one OskEcho, feeds it the player's buttons, speaks
 * the returned lines, and supplies the entry/exit gates plus the guest-buffer
 * grounding reads (see the Dissidia wiring for the reference implementation).
 */
#ifndef OGA_OSK_ECHO_H
#define OGA_OSK_ECHO_H

#include <string>

namespace oga {

/// PPSSPP OSK keyboards, in PPSSPP's own order (OskKeyboardDisplay in
/// Core/Dialog/PSPOskConstants.h), so a layout's value is its oskKeys index.
enum class OskLayout {
    LatinLower,   // OSK_KEYBOARD_LATIN_LOWERCASE, 12 x 5
    LatinUpper,   // OSK_KEYBOARD_LATIN_UPPERCASE, 12 x 5
    Hiragana,     // OSK_KEYBOARD_HIRAGANA, 13 x 6
    Katakana,     // OSK_KEYBOARD_KATAKANA, 13 x 6
    Korean,       // OSK_KEYBOARD_KOREAN, 12 x 5
    RussianLower, // OSK_KEYBOARD_RUSSIAN_LOWERCASE, 12 x 4
    RussianUpper, // OSK_KEYBOARD_RUSSIAN_UPPERCASE, 12 x 4
    FullLower,    // OSK_KEYBOARD_LATIN_FW_LOWERCASE, 12 x 4
    FullUpper,    // OSK_KEYBOARD_LATIN_FW_UPPERCASE, 12 x 4
};

/// PPSSPP's keyboard languages (OskKeyboardLanguage), the ring L and R step
/// through. Each has a lower and an upper layout; Korean has one for both.
enum class OskLanguage { English, Japanese, Korean, Russian, EnglishFullWidth };

struct OskEcho {
    // The Latin keyboards' size, which is where every field opens; other
    // layouts differ (cols()/rows()).
    static constexpr int kCols = 12;
    static constexpr int kRows = 5;
    static constexpr int kCount = kCols * kRows;

    bool live = false;                 // set by enter(), cleared on exit
    int idx = 0;                       // flat cursor (== selectedChar)
    OskLayout layout = OskLayout::LatinLower;
    OskLanguage lang = OskLanguage::English;
    int inputType = 0;                 // the field's inputtype; 0 allows every keyboard
    std::string text;                  // UTF-8 text mirror
    int maxChars = 12;                 // game outtextlength-1; adapter sets it

    /// UTF-8 label of one grid cell, or "" when out of range or an empty
    /// cell. Tables are verbatim PPSSPP oskKeys (see the .cpp).
    static const char* keyAt(OskLayout layout, int i);
    static int colsOf(OskLayout layout);
    static int rowsOf(OskLayout layout);
    int cols() const { return colsOf(layout); }
    int rows() const { return rowsOf(layout); }
    int count() const { return cols() * rows(); }
    /// The other case of the language's pair (itself for Korean).
    static OskLayout partner(OskLayout layout);
    /// English name of a language ("Japanese") and of a layout's case
    /// ("hiragana", "uppercase"; "" for Korean, which has no case).
    static const char* languageName(OskLanguage lang);
    static const char* caseName(OskLayout layout);
    /// Romanised words for one character a voice would garble, or nullptr:
    /// kana ("ka", "small tsu", "dakuten"), Cyrillic ("ya", "soft sign"),
    /// Hangul jamo and syllables ("giyeok", "han"), the kana grid's
    /// punctuation and blank cells ("blank"). Latin and full-width forms
    /// return nullptr (fold full-width with fold() first).
    static const char* romanize(const char* utf8char);
    /// A full-width form's ASCII twin ("ａ" -> "a", "￥" -> "\u00a5"), or
    /// the character unchanged.
    static std::string fold(const char* utf8char);
    /// What the engine says for one character: romanize() when it has
    /// words, otherwise fold() ("ka", "a", "1").
    static std::string label(const char* utf8char);

    /// "P P S S P P 1": UTF-8 code points joined with spaces.
    static std::string spell(const std::string& utf8);
    /// Code-point count (the cap is in characters, not bytes).
    static int charCount(const std::string& utf8);

    void reset();                      // stop tracking, cursor home, text kept
    std::string enter();               // start tracking; "Player name. ..."
    void seed(const std::string& t);   // prefill mirror (guest buffer read)
    void resync(const std::string& t); // adopt RAM text after a mismatch

    std::string keySpeech() const;     // "<key>. Row R of 5. Column C of 12."
    std::string nameSpeech() const;    // "Name <spelled>." / "Name is empty."
    std::string moveUp();
    std::string moveDown();
    std::string moveLeft();
    std::string moveRight();
    std::string type();    // Cross: "<key>. Name <spelled>." / at cap: "Full. ..."
    std::string erase();   // Circle: "Deleted <c>. Name <s>." / "Name is empty."
    std::string space();   // Square: "Space. Name <s>."
    std::string shift();   // Select: toggle case table, "Uppercase."/"Lowercase."
    /// L and R: step back or on through the languages the field allows,
    /// landing on the lower layout with the row and column clamped, as
    /// PPSSPP does. Returns "<Language>." (plus the case for Japanese).
    std::string prevLanguage();
    std::string nextLanguage();
    std::string where();   // Where-Is: "Name <name>. On <key>."
    std::string exitLine();// "Name <spelled>." for the exit announcement
};

}  // namespace oga

#endif  // OGA_OSK_ECHO_H
