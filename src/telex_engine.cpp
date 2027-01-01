#include "telex_engine.h"

#include <algorithm>
#include <array>

namespace wsly {

namespace {

// Bảng mã Unicode UTF-16 dựng sẵn (NFC) cho 12 nguyên âm tiếng Việt x 6 thanh điệu.
// Thứ tự thanh điệu: 0=ngang, 1=sắc, 2=huyền, 3=hỏi, 4=ngã, 5=nặng.
struct VowelTableEntry {
    char base;
    uint8_t mod; // 0=None, 1=Circumflex, 2=Breve, 3=Horn
    char16_t lower[6];
    char16_t upper[6];
};

constexpr VowelTableEntry kVowelTable[] = {
    {'a', 0, {u'a', u'\u00E1', u'\u00E0', u'\u1EA3', u'\u00E3', u'\u1EA1'},
             {u'A', u'\u00C1', u'\u00C0', u'\u1EA2', u'\u00C3', u'\u1EA0'}},
    {'a', 1, {u'\u00E2', u'\u1EA5', u'\u1EA7', u'\u1EA9', u'\u1EAB', u'\u1EAD'},
             {u'\u00C2', u'\u1EA4', u'\u1EA6', u'\u1EA8', u'\u1EAA', u'\u1EAC'}},
    {'a', 2, {u'\u0103', u'\u1EAF', u'\u1EB1', u'\u1EB3', u'\u1EB5', u'\u1EB7'},
             {u'\u0102', u'\u1EAE', u'\u1EB0', u'\u1EB2', u'\u1EB4', u'\u1EB6'}},
    {'e', 0, {u'e', u'\u00E9', u'\u00E8', u'\u1EBB', u'\u1EBD', u'\u1EB9'},
             {u'E', u'\u00C9', u'\u00C8', u'\u1EBA', u'\u1EBC', u'\u1EB8'}},
    {'e', 1, {u'\u00EA', u'\u1EBF', u'\u1EC1', u'\u1EC3', u'\u1EC5', u'\u1EC7'},
             {u'\u00CA', u'\u1EBE', u'\u1EC0', u'\u1EC2', u'\u1EC4', u'\u1EC6'}},
    {'i', 0, {u'i', u'\u00ED', u'\u00EC', u'\u1EC9', u'\u0129', u'\u1ECB'},
             {u'I', u'\u00CD', u'\u00CC', u'\u1EC8', u'\u0128', u'\u1ECA'}},
    {'o', 0, {u'o', u'\u00F3', u'\u00F2', u'\u1ECF', u'\u00F5', u'\u1ECD'},
             {u'O', u'\u00D3', u'\u00D2', u'\u1ECE', u'\u00D5', u'\u1ECC'}},
    {'o', 1, {u'\u00F4', u'\u1ED1', u'\u1ED3', u'\u1ED5', u'\u1ED7', u'\u1ED9'},
             {u'\u00D4', u'\u1ED0', u'\u1ED2', u'\u1ED4', u'\u1ED6', u'\u1ED8'}},
    {'o', 3, {u'\u01A1', u'\u1EDB', u'\u1EDD', u'\u1EDF', u'\u1EE1', u'\u1EE3'},
             {u'\u01A0', u'\u1EDA', u'\u1EDC', u'\u1EDE', u'\u1EE0', u'\u1EE2'}},
    {'u', 0, {u'u', u'\u00FA', u'\u00F9', u'\u1EE7', u'\u0169', u'\u1EE5'},
             {u'U', u'\u00DA', u'\u00D9', u'\u1EE6', u'\u0168', u'\u1EE4'}},
    {'u', 3, {u'\u01B0', u'\u1EE9', u'\u1EEB', u'\u1EED', u'\u1EEF', u'\u1EF1'},
             {u'\u01AF', u'\u1EE8', u'\u1EEA', u'\u1EEC', u'\u1EEE', u'\u1EF0'}},
    {'y', 0, {u'y', u'\u00FD', u'\u1EF3', u'\u1EF7', u'\u1EF9', u'\u1EF5'},
             {u'Y', u'\u00DD', u'\u1EF2', u'\u1EF6', u'\u1EF8', u'\u1EF4'}},
};

bool is_valid_onset(const std::string& onset) {
    if (onset.empty()) return true;
    static const std::array<const char*, 27> kOnsets = {
        "b", "c", "d", "g", "h", "k", "l", "m", "n", "p", "q", "r", "s", "t", "v", "x",
        "ch", "gh", "gi", "kh", "ng", "nh", "ph", "qu", "th", "tr",
        "ngh"
    };
    for (const char* o : kOnsets) {
        if (onset == o) return true;
    }
    return false;
}

bool is_valid_coda(const std::string& coda) {
    if (coda.empty()) return true;
    static const std::array<const char*, 8> kCodas = {
        "c", "m", "n", "p", "t", "ch", "ng", "nh"
    };
    for (const char* c : kCodas) {
        if (coda == c) return true;
    }
    return false;
}

bool is_stop_coda(const std::string& coda) {
    return coda == "c" || coda == "ch" || coda == "p" || coda == "t";
}

int tone_from_key(char lower_ch) {
    switch (lower_ch) {
        case 's': return 1; // sắc
        case 'f': return 2; // huyền
        case 'r': return 3; // hỏi
        case 'x': return 4; // ngã
        case 'j': return 5; // nặng
        default: return 0;
    }
}

} // namespace

bool TelexEngine::is_vowel_base(char c) {
    return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y';
}

char TelexEngine::to_lower_ascii(char c) {
    if (c >= 'A' && c <= 'Z') return static_cast<char>(c - 'A' + 'a');
    return c;
}

bool TelexEngine::is_upper_ascii(char c) {
    return c >= 'A' && c <= 'Z';
}

std::u16string TelexEngine::ascii_to_u16(const std::string& s) {
    std::u16string out;
    out.reserve(s.size());
    for (char c : s) {
        out.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
    }
    return out;
}

char16_t TelexEngine::to_lower_vi(char16_t ch) {
    if (ch >= u'A' && ch <= u'Z') return static_cast<char16_t>(ch - u'A' + u'a');
    if (ch == u'\u0110') return u'\u0111';
    for (const auto& entry : kVowelTable) {
        for (int t = 0; t < 6; ++t) {
            if (ch == entry.upper[t]) return entry.lower[t];
        }
    }
    return ch;
}

char16_t TelexEngine::to_upper_vi(char16_t ch) {
    if (ch >= u'a' && ch <= u'z') return static_cast<char16_t>(ch - u'a' + u'A');
    if (ch == u'\u0111') return u'\u0110';
    for (const auto& entry : kVowelTable) {
        for (int t = 0; t < 6; ++t) {
            if (ch == entry.lower[t]) return entry.upper[t];
        }
    }
    return ch;
}

bool TelexEngine::is_upper_vi(char16_t ch) {
    return to_lower_vi(ch) != ch;
}

std::u16string TelexEngine::to_lower_vi_str(const std::u16string& s) {
    std::u16string out;
    out.reserve(s.size());
    for (char16_t ch : s) out.push_back(to_lower_vi(ch));
    return out;
}

std::u16string TelexEngine::apply_casing(const std::u16string& source, const std::u16string& target) {
    if (source.empty() || target.empty()) return target;
    bool first_upper = is_upper_vi(source[0]);
    bool all_upper = (source.size() >= 2);
    for (char16_t ch : source) {
        if (!is_upper_vi(ch)) {
            all_upper = false;
            break;
        }
    }
    std::u16string out = target;
    if (all_upper) {
        for (char16_t& ch : out) ch = to_upper_vi(ch);
    } else if (first_upper) {
        out[0] = to_upper_vi(out[0]);
    }
    return out;
}

char16_t TelexEngine::encode_letter(const Letter& l, int tone) {
    if (l.base == 'd' && l.is_d_bar) {
        return l.is_upper ? u'\u0110' : u'\u0111'; // Đ / đ
    }
    if (is_vowel_base(l.base)) {
        uint8_t m = static_cast<uint8_t>(l.mod);
        for (const auto& entry : kVowelTable) {
            if (entry.base == l.base && entry.mod == m) {
                int t = (tone >= 0 && tone <= 5) ? tone : 0;
                return l.is_upper ? entry.upper[t] : entry.lower[t];
            }
        }
    }
    char c = l.is_upper ? static_cast<char>(l.base - 'a' + 'A') : l.base;
    return static_cast<char16_t>(static_cast<unsigned char>(c));
}

bool TelexEngine::decode_char16(char16_t ch, Letter& out_letter, int& out_tone) {
    out_letter = Letter{};
    out_tone = 0;
    if (ch == u'\u0111') {
        out_letter.base = 'd';
        out_letter.is_upper = false;
        out_letter.is_d_bar = true;
        return true;
    }
    if (ch == u'\u0110') {
        out_letter.base = 'd';
        out_letter.is_upper = true;
        out_letter.is_d_bar = true;
        return true;
    }
    for (const auto& entry : kVowelTable) {
        for (int t = 0; t < 6; ++t) {
            if (ch == entry.lower[t]) {
                out_letter.base = entry.base;
                out_letter.is_upper = false;
                out_letter.mod = static_cast<VowelMod>(entry.mod);
                out_tone = t;
                return true;
            }
            if (ch == entry.upper[t]) {
                out_letter.base = entry.base;
                out_letter.is_upper = true;
                out_letter.mod = static_cast<VowelMod>(entry.mod);
                out_tone = t;
                return true;
            }
        }
    }
    if ((ch >= u'a' && ch <= u'z') || (ch >= u'A' && ch <= u'Z')) {
        char c = static_cast<char>(ch);
        out_letter.base = to_lower_ascii(c);
        out_letter.is_upper = is_upper_ascii(c);
        return true;
    }
    return false;
}

void TelexEngine::clear_current_word() {
    raw_keys_.clear();
    display_.clear();
    letters_.clear();
    tone_ = 0;
    locked_raw_ = false;
    undo_d_ = false;
    undo_circumflex_ = false;
    undo_w_ = false;
    undo_tone_ = false;
    has_vietnamese_transform_ = false;
}

void TelexEngine::reset() {
    clear_current_word();
    history_.clear();
}

void TelexEngine::set_vietnamese_mode(bool enabled) {
    if (vietnamese_mode_ == enabled) return;
    vietnamese_mode_ = enabled;

    if (!config_.keep_buffer_on_switch) {
        reset();
        return;
    }

    // Passive Buffer: Khi chuyển từ EN -> VI giữa chừng (vd đang có "la"),
    // giữ nguyên buffer và phân tích lại cấu trúc âm tiết để gõ tiếp ("wms" -> "lắm").
    if (enabled && !display_.empty()) {
        bool ok = reparse_from_display();
        locked_raw_ = !(ok && is_valid_vietnamese_prefix());
        undo_d_ = false;
        undo_circumflex_ = false;
        undo_w_ = false;
        undo_tone_ = false;
    }
}

void TelexEngine::on_user_ctrl_backspace() {
    if (!display_.empty()) {
        // Xóa từ hiện tại, GIỮ history_ để nếu xóa ngược tiếp vẫn bỏ dấu được từ trước đó!
        clear_current_word();
    } else if (!history_.empty()) {
        history_.pop_back();
    }
}

void TelexEngine::on_user_backspace() {
    if (display_.empty()) {
        // Nếu từ hiện tại đang rỗng mà có lịch sử từ ngay trước dấu cách:
        // Giảm số dấu cách; khi xóa hết dấu cách cuối cùng -> khôi phục lại từ trước đó
        // để người dùng có thể gõ tiếp dấu (vd: "lai " -> BS -> "j" -> "lại").
        if (!history_.empty()) {
            WordRecord& prev = history_.back();
            if (prev.trailing_spaces > 1) {
                prev.trailing_spaces--;
                return;
            }
            display_ = std::move(prev.display);
            raw_keys_ = std::move(prev.raw_keys);
            locked_raw_ = prev.locked_raw;
            history_.pop_back();

            undo_d_ = false;
            undo_circumflex_ = false;
            undo_w_ = false;
            undo_tone_ = false;
            bool ok = reparse_from_display();
            if (!locked_raw_) {
                locked_raw_ = !ok;
            } else if (ok && is_valid_vietnamese_prefix()) {
                // Nếu từ khôi phục đã là tiền tố tiếng Việt hợp lệ thì mở khóa luôn
                locked_raw_ = false;
            }
        }
        return;
    }

    display_.pop_back();
    if (!raw_keys_.empty()) {
        raw_keys_.pop_back();
    }
    if (display_.empty()) {
        // Chỉ xóa từ hiện tại, GIỮ nguyên history_ để nếu xóa tiếp dấu cách phía trước vẫn recall được!
        clear_current_word();
        return;
    }

    // Luôn phân tích lại từ còn lại sau mỗi lần Backspace (kể cả khi trước đó bị locked_raw_!):
    // Ví dụ gõ nhầm "muoons cái" -> xóa "cái " -> xóa "oons" còn "mu" ->
    // "mu" là tiền tố tiếng Việt hợp lệ -> tự động mở khóa locked_raw_ = false để gõ tiếp thành "muốn"!
    bool ok = reparse_from_display();
    if (ok && is_valid_vietnamese_prefix()) {
        locked_raw_ = false;
        if (!has_vietnamese_transform_) {
            raw_keys_.clear();
            for (char16_t ch : display_) {
                if (ch < 0x80) raw_keys_.push_back(static_cast<char>(ch));
            }
        }
        undo_d_ = false;
        undo_circumflex_ = false;
        undo_w_ = false;
        undo_tone_ = false;
    } else {
        locked_raw_ = true;
    }
}

KeyProcessResult TelexEngine::check_auto_correct_on_boundary(bool is_space) {
    KeyProcessResult res{};
    std::u16string committed_display = display_;
    std::string committed_raw = raw_keys_;
    bool committed_locked = locked_raw_;

    if (vietnamese_mode_ && config_.enable_auto_correct &&
        !display_.empty() && !config_.auto_correct_rules.empty()) {
        std::u16string cur_lower = to_lower_vi_str(display_);
        std::u16string raw_lower = to_lower_vi_str(ascii_to_u16(raw_keys_));
        for (const auto& rule : config_.auto_correct_rules) {
            if (rule.trigger.empty() || rule.replacement.empty()) continue;
            std::u16string trig_lower = to_lower_vi_str(rule.trigger);
            if (cur_lower == trig_lower || raw_lower == trig_lower) {
                std::u16string final_rep = apply_casing(display_, rule.replacement);
                if (final_rep != display_) {
                    size_t common = 0;
                    size_t min_len = std::min(display_.size(), final_rep.size());
                    while (common < min_len && display_[common] == final_rep[common]) {
                        ++common;
                    }
                    res.modified = true;
                    res.backspaces = display_.size() - common;
                    res.replacement = final_rep.substr(common);
                    committed_display = final_rep;
                    committed_raw.clear();
                    committed_locked = false;
                }
                break;
            }
        }
    }

    if (is_space) {
        if (!committed_display.empty()) {
            constexpr size_t kMaxHistory = 16;
            if (history_.size() >= kMaxHistory) {
                history_.erase(history_.begin());
            }
            history_.push_back(WordRecord{
                std::move(committed_display),
                std::move(committed_raw),
                committed_locked,
                1
            });
            clear_current_word();
        } else if (!history_.empty()) {
            history_.back().trailing_spaces++;
        }
    } else {
        reset();
    }
    return res;
}

bool TelexEngine::reparse_from_display() {
    letters_.clear();
    tone_ = 0;
    has_vietnamese_transform_ = false;
    for (char16_t ch : display_) {
        Letter l;
        int t = 0;
        if (!decode_char16(ch, l, t)) {
            letters_.clear();
            tone_ = 0;
            has_vietnamese_transform_ = false;
            return false;
        }
        if (t != 0) {
            tone_ = t;
            has_vietnamese_transform_ = true;
        }
        if (l.is_d_bar || l.mod != VowelMod::None) {
            has_vietnamese_transform_ = true;
        }
        letters_.push_back(l);
    }
    return true;
}

TelexEngine::SyllableParts TelexEngine::parse_syllable() const {
    SyllableParts parts{};
    const size_t n = letters_.size();
    if (n == 0) {
        parts.valid_structure = true;
        return parts;
    }

    size_t i = 0;
    // 1. Tìm phụ âm đầu (onset)
    // Xử lý đặc biệt: "qu" và "gi" khi có nguyên âm theo sau.
    if (n >= 2 && letters_[0].base == 'q' && letters_[1].base == 'u' && letters_[1].mod == VowelMod::None) {
        if (n >= 3 && is_vowel_base(letters_[2].base)) {
            i = 2; // "qu" là phụ âm đầu
        } else {
            i = 1; // mới gõ "qu" chưa có nguyên âm sau
        }
    } else if (n >= 2 && letters_[0].base == 'g' && letters_[1].base == 'i' && letters_[1].mod == VowelMod::None) {
        if (n >= 3 && is_vowel_base(letters_[2].base)) {
            i = 2; // "gi" là phụ âm đầu (vd: già, giấy, giường, giết)
        } else {
            i = 1; // "gì", "gìn" -> 'i' là nguyên âm mang dấu
        }
    } else {
        while (i < n && !is_vowel_base(letters_[i].base)) {
            ++i;
        }
    }
    parts.onset_end = i;

    // 2. Cụm nguyên âm
    while (i < n && is_vowel_base(letters_[i].base)) {
        ++i;
    }
    parts.vowel_end = i;

    // 3. Phụ âm cuối: mọi ký tự sau vowel_end đều phải là phụ âm
    for (size_t k = i; k < n; ++k) {
        if (is_vowel_base(letters_[k].base)) {
            parts.valid_structure = false;
            return parts;
        }
    }

    parts.valid_structure = true;
    return parts;
}

int TelexEngine::find_tone_vowel_index(const SyllableParts& parts) const {
    if (!parts.valid_structure) return -1;
    const size_t v_start = parts.onset_end;
    const size_t v_end = parts.vowel_end;
    if (v_end <= v_start) return -1;

    const size_t v_count = v_end - v_start;
    if (v_count == 1) {
        return static_cast<int>(v_start);
    }

    // Ưu tiên nguyên âm có dấu mũ/trăng/móc đặc trưng: â, ă, ê, ô, ơ.
    // Trong cụm "ươ", luôn đặt dấu trên 'ơ' (nằm ở vị trí thứ 2).
    int special_idx = -1;
    for (size_t i = v_start; i < v_end; ++i) {
        const Letter& l = letters_[i];
        if (l.mod == VowelMod::Circumflex || l.mod == VowelMod::Breve ||
            (l.mod == VowelMod::Horn && l.base == 'o')) {
            special_idx = static_cast<int>(i);
        }
    }
    if (special_idx != -1) {
        return special_idx;
    }

    // Cụm "ưu" -> đặt dấu lên chữ đầu ('ư'): cứu, lưu, hữu, tựu.
    if (v_count == 2 && letters_[v_start].base == 'u' && letters_[v_start].mod == VowelMod::Horn &&
        letters_[v_start + 1].base == 'u') {
        return static_cast<int>(v_start);
    }

    const bool has_coda = (v_end < letters_.size());

    if (v_count >= 3) {
        // oai, oay, oeo, uai, uay, uya, uyu... -> nguyên âm giữa
        return static_cast<int>(v_start + 1);
    }

    // v_count == 2, không có mũ/trăng/ơ
    char v0 = letters_[v_start].base;
    char v1 = letters_[v_start + 1].base;

    if (has_coda) {
        // Có phụ âm cuối: toán, hoàn, tuần, huyết, tuyển, hoạt, khoét -> nguyên âm thứ 2
        return static_cast<int>(v_start + 1);
    }

    // Không có phụ âm cuối: kiểm tra 3 cặp đặc biệt oa, oe, uy
    bool is_oa_oe_uy = (v0 == 'o' && (v1 == 'a' || v1 == 'e')) || (v0 == 'u' && v1 == 'y');
    if (is_oa_oe_uy) {
        if (config_.tone_style == TonePlacementStyle::Modern) {
            return static_cast<int>(v_start + 1); // hoà, khoẻ, thuý
        } else {
            return static_cast<int>(v_start);     // hòa, khỏe, thúy
        }
    }

    // Các cặp mở còn lại: ai, ao, au, ay, eo, ia, iu, oi, ua, ui, ưa, ưi -> nguyên âm thứ 1
    return static_cast<int>(v_start);
}

bool TelexEngine::is_valid_vietnamese_prefix() const {
    if (letters_.empty()) return true;

    SyllableParts parts = parse_syllable();
    if (!parts.valid_structure) return false;

    // 1. Kiểm tra phụ âm đầu
    std::string onset;
    for (size_t i = 0; i < parts.onset_end; ++i) {
        if (letters_[i].is_d_bar && i != 0) return false;
        if (letters_[i].is_d_bar && parts.onset_end > 1) return false;
        onset.push_back(letters_[i].base);
    }
    if (!is_valid_onset(onset)) return false;

    const size_t v_start = parts.onset_end;
    const size_t v_end = parts.vowel_end;
    const size_t v_count = v_end - v_start;

    // 2. Quy tắc tương thích phụ âm đầu với nguyên âm đầu tiên
    if (v_count > 0) {
        char first_v = letters_[v_start].base;
        VowelMod first_m = letters_[v_start].mod;
        if (onset == "q") {
            // 'q' chỉ đi với 'u' (khi chưa có nguyên âm sau 'u')
            if (first_v != 'u' || first_m != VowelMod::None) return false;
        }
        if (onset == "k" || onset == "gh" || onset == "ngh") {
            if (first_v != 'e' && first_v != 'i' && first_v != 'y') return false;
        }
        if (onset == "c" || onset == "ng") {
            if (first_v == 'e' || first_v == 'i' || first_v == 'y') return false;
        }
        if (onset == "g") {
            // 'g' được phép đi với 'i' (gì, gìn, già, giấy...), chỉ cấm 'e' và 'y'
            if (first_v == 'e' || first_v == 'y') return false;
        }
        if (onset == "gi") {
            // Sau "gi", không thể có 'i' thứ 2 như "gii"
            if (first_v == 'i') return false;
        }
    }

    // 3. Kiểm tra cụm nguyên âm
    if (v_count > 3) return false;

    std::string v_pattern;
    for (size_t i = v_start; i < v_end; ++i) {
        char b = letters_[i].base;
        VowelMod m = letters_[i].mod;
        if (b == 'a' && m == VowelMod::Circumflex) v_pattern.push_back('A');      // â
        else if (b == 'a' && m == VowelMod::Breve) v_pattern.push_back('W');      // ă
        else if (b == 'e' && m == VowelMod::Circumflex) v_pattern.push_back('E'); // ê
        else if (b == 'o' && m == VowelMod::Circumflex) v_pattern.push_back('O'); // ô
        else if (b == 'o' && m == VowelMod::Horn) v_pattern.push_back('R');       // ơ
        else if (b == 'u' && m == VowelMod::Horn) v_pattern.push_back('U');       // ư
        else v_pattern.push_back(b);
    }

    std::string coda;
    for (size_t i = v_end; i < letters_.size(); ++i) {
        if (letters_[i].is_d_bar) return false;
        coda.push_back(letters_[i].base);
    }

    if (v_count == 2) {
        // Danh sách cặp 2 nguyên âm hợp lệ (bao gồm cả đang gõ dở trước khi thêm mũ/móc)
        static constexpr const char* kValidV2[] = {
            "ai", "ao", "au", "ay",
            "Au", "Ay",           // âu, ây
            "eo", "Eu", "eu",     // eo, êu, eu(đang gõ êu)
            "ia", "iE", "ie", "iu",
            "oa", "oW", "oe", "oi", // oa, oă, oe, oi
            "Oi",                 // ôi
            "Ri",                 // ơi
            "ua", "uA", "uE", "ue", "ui", "uO", "uo", "uR", "uy",
            "Ua", "Ui", "UR", "Uo", "Uu", // ưa, ưi, ươ, ưo, ưu
            "yE", "ye"            // yê, ye(đang gõ yê)
        };
        bool found = false;
        for (const char* p : kValidV2) {
            if (v_pattern == p) {
                found = true;
                break;
            }
        }
        if (!found) return false;

        // Xử lý tiếng Anh cực hay gặp: "user"/"use" (u+s -> ú, +e -> úe) hoặc "eu" có dấu trên e (es + u -> éu)
        // Khi gõ "thuê", chữ 'u' chưa có dấu sắc/hỏi/ngã trước khi gõ 'e'.
        if (v_pattern == "ue" && onset.empty() && tone_ != 0) {
            return false;
        }
        if (v_pattern == "eu" && tone_ != 0 && coda.empty()) {
            // "ếu" phải có mũ ê (Eu); "esu" hay tiếng Anh không hợp lệ nếu chưa thành ê
            // Nhưng người gõ "nêu" -> "n e u e s" hoặc "n e e u s" (đã có ê). Nếu "n e s u" -> tiếng Anh?
            // Giữ an toàn: chỉ chặn khi onset rỗng (như "euro", "euse...")
            if (onset.empty()) return false;
        }
        if (v_pattern == "ye" && onset.empty() && tone_ != 0) {
            // "yes" -> y + e + s -> yé (nhưng "yes" là từ tiếng Anh, còn "yến" gõ y+e+e+n+s)
            // Nếu chỉ có "ye" + tone mà chưa có mũ ê và không có coda -> dễ là "yes"
            if (coda.empty() && tone_ == 1) return false;
        }
    } else if (v_count == 3) {
        static constexpr const char* kValidV3[] = {
            "iEu", "ieu",
            "oai", "oay", "oeo",
            "uAy", "uay",
            "uOi", "uoi",
            "uya", "uyE", "uye", "uyu",
            "URi", "Uoi", "URu", "Uou",
            "yEu", "yeu"
        };
        bool found = false;
        for (const char* p : kValidV3) {
            if (v_pattern == p) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }

    // 4. Kiểm tra phụ âm cuối (coda)
    if (!coda.empty()) {
        if (v_count == 0) return false;
        if (!is_valid_coda(coda)) return false;

        // Các vần mở / bán nguyên âm cuối (ai, ao, au, ay, âu, ây, eo, êu, ia, iu, oi, ôi, ơi,
        // ua, ui, ưa, ưi, ưu, iêu, oai, oay, oeo, uây, uôi, uya, uyu, ươi, ươu, yêu) KHÔNG có phụ âm cuối!
        if (v_count == 2) {
            bool allows_coda =
                v_pattern == "iE" || v_pattern == "ie" ||
                v_pattern == "oa" || v_pattern == "oW" || v_pattern == "oe" ||
                v_pattern == "uA" || (v_pattern == "ua" && (coda == "n" || coda == "t")) ||
                v_pattern == "uE" || v_pattern == "ue" ||
                v_pattern == "uO" || v_pattern == "uo" || v_pattern == "uR" ||
                v_pattern == "uy" || v_pattern == "UR" || v_pattern == "Uo" ||
                v_pattern == "yE" || v_pattern == "ye";
            if (!allows_coda) return false;
        } else if (v_count == 3) {
            // Chỉ "uyê" (và đang gõ "uye") có phụ âm cuối (tuyển, chuyện, nguyên, khuyết...)
            if (v_pattern != "uyE" && v_pattern != "uye") return false;
        }

        // Quy tắc ch / nh chỉ đi với a, ê, i, y, oa, uy
        if (coda == "ch" || coda == "nh") {
            bool ok_ch_nh =
                v_pattern == "a" || v_pattern == "E" || v_pattern == "e" ||
                v_pattern == "i" || v_pattern == "y" ||
                v_pattern == "oa" || v_pattern == "uy";
            if (!ok_ch_nh) return false;
        }

        // Quy tắc thanh điệu với phụ âm cuối tắc (c, ch, p, t): CHỈ ngang (đang gõ), sắc (1), nặng (5)!
        // Ngăn triệt để lỗi biến "text" -> "tẽt", "next" -> "nẽt", "export" -> "ẽp..."
        if (is_stop_coda(coda) && (tone_ == 2 || tone_ == 3 || tone_ == 4)) {
            return false;
        }
    }

    return true;
}

bool TelexEngine::try_upgrade_uo_to_uow(const SyllableParts& parts) {
    if (!parts.valid_structure) return false;
    const size_t v_start = parts.onset_end;
    const size_t v_end = parts.vowel_end;
    const size_t v_count = v_end - v_start;
    if (v_count < 2) return false;

    // Kiểm tra cặp nguyên âm đầu tiên là (u, o) với ít nhất 1 chữ có dấu móc (uơ hoặc ưo)
    // Và đằng sau cặp (u, o) đã có thêm nguyên âm thứ 3 (i/u) hoặc có phụ âm cuối (c/m/n/ng/p/t)
    bool has_after_uo = (v_count >= 3) || (v_end < letters_.size());
    if (!has_after_uo) return false;

    Letter& l0 = letters_[v_start];
    Letter& l1 = letters_[v_start + 1];
    if (l0.base == 'u' && l1.base == 'o') {
        if ((l0.mod == VowelMod::None && l1.mod == VowelMod::Horn) ||
            (l0.mod == VowelMod::Horn && l1.mod == VowelMod::None)) {
            l0.mod = VowelMod::Horn;
            l1.mod = VowelMod::Horn;
            has_vietnamese_transform_ = true;
            return true;
        }
    }
    return false;
}

std::u16string TelexEngine::render_letters() const {
    std::u16string out;
    out.reserve(letters_.size());
    SyllableParts parts = parse_syllable();
    int tone_idx = (tone_ != 0) ? find_tone_vowel_index(parts) : -1;

    for (size_t i = 0; i < letters_.size(); ++i) {
        int t = (static_cast<int>(i) == tone_idx) ? tone_ : 0;
        out.push_back(encode_letter(letters_[i], t));
    }
    return out;
}

KeyProcessResult TelexEngine::make_diff_and_commit(const std::u16string& new_display, char input_ch) {
    KeyProcessResult res{};

    // Tối ưu Zero-Latency Pass-Through:
    // Nếu new_display chính là display_ cũ + đúng ký tự ASCII người dùng vừa gõ -> KHÔNG CHẶN PHÍM!
    char16_t input_u16 = static_cast<char16_t>(static_cast<unsigned char>(input_ch));
    if (new_display.size() == display_.size() + 1 &&
        new_display.compare(0, display_.size(), display_) == 0 &&
        new_display.back() == input_u16) {
        display_ = new_display;
        res.modified = false;
        return res;
    }

    // Minimal-Diff Replacement: tìm tiền tố chung dài nhất
    size_t common = 0;
    const size_t min_len = std::min(display_.size(), new_display.size());
    while (common < min_len && display_[common] == new_display[common]) {
        ++common;
    }

    res.modified = true;
    res.backspaces = display_.size() - common;
    res.replacement = new_display.substr(common);
    display_ = new_display;
    return res;
}

KeyProcessResult TelexEngine::restore_to_raw(char input_ch) {
    locked_raw_ = true;
    letters_.clear();
    tone_ = 0;
    has_vietnamese_transform_ = false;
    std::u16string raw_u16 = ascii_to_u16(raw_keys_);
    return make_diff_and_commit(raw_u16, input_ch);
}

KeyProcessResult TelexEngine::process_alpha(char ch) {
    const char lower = to_lower_ascii(ch);
    const bool upper = is_upper_ascii(ch);

    raw_keys_.push_back(ch);

    // Chế độ Tiếng Anh (Passive Buffer):
    // Âm thầm lưu từ đang gõ để nếu người dùng chuyển sang Tiếng Việt giữa chừng ("la" -> "lắm")
    // thì không phải xóa đi gõ lại. Luôn trả về modified=false (0ms pass-through)!
    if (!vietnamese_mode_) {
        Letter l;
        l.base = lower;
        l.is_upper = upper;
        letters_.push_back(l);
        return make_diff_and_commit(display_ + static_cast<char16_t>(static_cast<unsigned char>(ch)), ch);
    }

    // Nếu từ này đã bị khóa sang raw (đã hoàn tác tiếng Anh / sai chính tả TV),
    // cho tất cả phím sau đi qua thẳng!
    if (locked_raw_) {
        return make_diff_and_commit(display_ + static_cast<char16_t>(static_cast<unsigned char>(ch)), ch);
    }

    // Nếu buffer hiện tại đã quá dài (tiếng Việt tối đa 7 chữ cái như "nghiêng"), chắc chắn không phải 1 âm tiết TV
    if (letters_.size() >= 8) {
        if (config_.auto_restore_english && has_vietnamese_transform_) {
            return restore_to_raw(ch);
        }
        locked_raw_ = true;
        return make_diff_and_commit(display_ + static_cast<char16_t>(static_cast<unsigned char>(ch)), ch);
    }

    SyllableParts parts = parse_syllable();
    bool transformed = false;
    bool did_undo = false;

    // -------------------------------------------------------------------------
    // 1. Kiểm tra biến đổi Telex khi cấu trúc hiện tại đang hợp lệ tiếng Việt
    // -------------------------------------------------------------------------
    if (parts.valid_structure && is_valid_vietnamese_prefix()) {
        // (1a) Phụ âm đ: dd -> đ, ddd -> dd
        if (lower == 'd' && !undo_d_ && !letters_.empty() && letters_[0].base == 'd') {
            if (!letters_[0].is_d_bar) {
                letters_[0].is_d_bar = true;
                has_vietnamese_transform_ = true;
                transformed = true;
            } else {
                // Hoàn tác đ -> d + chèn 'd' vừa gõ
                letters_[0].is_d_bar = false;
                undo_d_ = true;
                did_undo = true;
                Letter l;
                l.base = lower;
                l.is_upper = upper;
                letters_.push_back(l);
                transformed = true;
            }
        }

        // (1b) Dấu mũ: aa -> â, ee -> ê, oo -> ô (và hoàn tác aaa -> aa, eee -> ee, ooo -> oo)
        if (!transformed && (lower == 'a' || lower == 'e' || lower == 'o') && !undo_circumflex_) {
            // Ngoại lệ vần "oeo" (ngoèo, khoèo, ngoẻo...): tiếng Việt không có vần "ôe",
            // nên khi đang có cụm "oe" (chưa có phụ âm cuối) và gõ 'o' thì nối thẳng thành "oeo".
            bool is_oeo_forming =
                (lower == 'o' &&
                 parts.vowel_end - parts.onset_end == 2 &&
                 parts.vowel_end == letters_.size() &&
                 letters_[parts.onset_end].base == 'o' &&
                 letters_[parts.onset_end].mod == VowelMod::None &&
                 letters_[parts.onset_end + 1].base == 'e' &&
                 letters_[parts.onset_end + 1].mod == VowelMod::None);

            // Tìm nguyên âm khớp trong cụm nguyên âm
            int match_idx = -1;
            if (!is_oeo_forming) {
                for (size_t i = parts.onset_end; i < parts.vowel_end; ++i) {
                    if (letters_[i].base == lower) {
                        match_idx = static_cast<int>(i);
                        break;
                    }
                }
            }
            if (match_idx != -1) {
                Letter& target = letters_[static_cast<size_t>(match_idx)];
                if (target.mod != VowelMod::Circumflex) {
                    // Tránh biến đổi nếu có cụm 'uơ' -> 'o' thành 'uô' khi đã là ươ? Nếu là ươ mà gõ o -> đổi về uô
                    if (target.base == 'o' && target.mod == VowelMod::Horn &&
                        static_cast<size_t>(match_idx) > parts.onset_end &&
                        letters_[static_cast<size_t>(match_idx - 1)].base == 'u' &&
                        letters_[static_cast<size_t>(match_idx - 1)].mod == VowelMod::Horn) {
                        letters_[static_cast<size_t>(match_idx - 1)].mod = VowelMod::None;
                    }
                    target.mod = VowelMod::Circumflex;
                    has_vietnamese_transform_ = true;
                    transformed = true;
                } else {
                    // Hoàn tác: bỏ mũ và thêm ký tự gốc
                    target.mod = VowelMod::None;
                    undo_circumflex_ = true;
                    did_undo = true;
                    Letter l;
                    l.base = lower;
                    l.is_upper = upper;
                    letters_.push_back(l);
                    transformed = true;
                }
            }
        }

        // (1c) Phím 'w': aw -> ă, ow -> ơ, uw -> ư, uow -> uơ/ươ, hoặc w -> ư
        if (!transformed && lower == 'w' && !undo_w_) {
            const size_t v_start = parts.onset_end;
            const size_t v_end = parts.vowel_end;
            const size_t v_count = v_end - v_start;

            // Trường hợp đặc biệt: cụm "uo" / "uô" / "ưo" / "uơ" / "ươ"
            if (v_count >= 2 && letters_[v_start].base == 'u' && letters_[v_start + 1].base == 'o') {
                Letter& lu = letters_[v_start];
                Letter& lo = letters_[v_start + 1];
                bool has_after = (v_count >= 3) || (v_end < letters_.size());

                if (lu.mod == VowelMod::Horn && lo.mod == VowelMod::Horn) {
                    // Đã là ươ -> hoàn tác về uo + w
                    lu.mod = VowelMod::None;
                    lo.mod = VowelMod::None;
                    undo_w_ = true;
                    did_undo = true;
                    Letter l;
                    l.base = lower;
                    l.is_upper = upper;
                    letters_.push_back(l);
                    transformed = true;
                } else if (lu.mod == VowelMod::None && lo.mod == VowelMod::Horn && !has_after) {
                    // Đang là uơ (chưa có hậu tố, vd "huow" + "w") -> hoàn tác về uo + w
                    lo.mod = VowelMod::None;
                    undo_w_ = true;
                    did_undo = true;
                    Letter l;
                    l.base = lower;
                    l.is_upper = upper;
                    letters_.push_back(l);
                    transformed = true;
                } else if (lu.mod == VowelMod::Horn && lo.mod == VowelMod::None) {
                    // Đang là ưo + w -> nâng thành ươ
                    lo.mod = VowelMod::Horn;
                    has_vietnamese_transform_ = true;
                    transformed = true;
                } else {
                    // uo hoặc uô + w:
                    // Nếu đã có nguyên âm sau hoặc phụ âm cuối -> nâng cả 2 thành ươ (vd duocw -> được, nguoiw -> người)
                    // Nếu chưa có chữ sau -> thành uơ (vd thuowr -> thuở, huow -> huơ; sau đó gõ tiếp sẽ tự nâng lên ươ)
                    lo.mod = VowelMod::Horn;
                    if (has_after) {
                        lu.mod = VowelMod::Horn;
                    }
                    has_vietnamese_transform_ = true;
                    transformed = true;
                }
            } else {
                // Tìm a, o, u trong cụm nguyên âm (ưu tiên từ trái sang phải; riêng 'ưu' thì ưu tiên 'u' đầu)
                int target_idx = -1;
                for (size_t i = v_start; i < v_end; ++i) {
                    char b = letters_[i].base;
                    if (b == 'a' || b == 'o' || b == 'u') {
                        target_idx = static_cast<int>(i);
                        // Nếu gặp 'o' đứng sau 'a' (ao) không biến 'o' thành 'ơ'; nếu gặp 'a' đứng sau 'o' (oa) -> ưu tiên 'a' thành 'oă' (vd: hoặc, ngoằn)!
                        if (b == 'o' && i + 1 < v_end && letters_[i + 1].base == 'a') {
                            target_idx = static_cast<int>(i + 1);
                        }
                        break;
                    }
                }

                if (target_idx != -1) {
                    Letter& target = letters_[static_cast<size_t>(target_idx)];
                    VowelMod want = (target.base == 'a') ? VowelMod::Breve : VowelMod::Horn;
                    if (target.mod != want) {
                        target.mod = want;
                        has_vietnamese_transform_ = true;
                        transformed = true;
                    } else if (target.from_w && letters_.size() == static_cast<size_t>(target_idx) + 1) {
                        // 'w' vừa biến thành 'ư', gõ 'w' lần nữa -> hoàn tác thành đúng 1 chữ 'w' (ww -> w)
                        target.base = 'w';
                        target.mod = VowelMod::None;
                        target.from_w = false;
                        undo_w_ = true;
                        did_undo = true;
                        transformed = true;
                    } else {
                        // Hoàn tác: bỏ ă/ơ/ư và thêm 'w'
                        target.mod = VowelMod::None;
                        undo_w_ = true;
                        did_undo = true;
                        Letter l;
                        l.base = lower;
                        l.is_upper = upper;
                        letters_.push_back(l);
                        transformed = true;
                    }
                } else if (config_.allow_w_as_u_horn && v_count == 0 && v_end == letters_.size()) {
                    // w đứng đầu từ hoặc ngay sau phụ âm đầu hợp lệ (trừ k, q, gh, ngh, p) -> 'ư'
                    std::string onset;
                    for (size_t i = 0; i < parts.onset_end; ++i) onset.push_back(letters_[i].base);
                    bool onset_allows_u_horn = (onset != "k" && onset != "q" && onset != "gh" &&
                                                onset != "ngh" && onset != "p");
                    if (onset_allows_u_horn) {
                        Letter l;
                        l.base = 'u';
                        l.is_upper = upper;
                        l.mod = VowelMod::Horn;
                        l.from_w = true;
                        letters_.push_back(l);
                        has_vietnamese_transform_ = true;
                        transformed = true;
                    }
                }
            }
        }

        // (1d) Thanh điệu: s, f, r, x, j và xóa dấu z
        if (!transformed && parts.vowel_end > parts.onset_end) {
            int new_tone = tone_from_key(lower);
            if (new_tone != 0 && !undo_tone_) {
                // Kiểm tra quy tắc phụ âm cuối tắc (c, ch, p, t) không nhận f, r, x
                std::string coda;
                for (size_t i = parts.vowel_end; i < letters_.size(); ++i) {
                    coda.push_back(letters_[i].base);
                }
                bool tone_compatible = !(is_stop_coda(coda) && (new_tone == 2 || new_tone == 3 || new_tone == 4));

                if (tone_compatible) {
                    if (tone_ == new_tone) {
                        // Gõ lặp phím thanh (vd ass -> as, boss -> boss, tesst -> test): hoàn tác dấu + chèn ký tự
                        tone_ = 0;
                        undo_tone_ = true;
                        did_undo = true;
                        Letter l;
                        l.base = lower;
                        l.is_upper = upper;
                        letters_.push_back(l);
                        transformed = true;
                    } else {
                        tone_ = new_tone;
                        has_vietnamese_transform_ = true;
                        transformed = true;
                    }
                }
            } else if (lower == 'z' && tone_ != 0) {
                tone_ = 0;
                transformed = true;
            }
        }
    }

    // -------------------------------------------------------------------------
    // 2. Nếu không phải phím biến đổi Telex -> nối thêm ký tự bình thường
    // -------------------------------------------------------------------------
    if (!transformed) {
        Letter l;
        l.base = lower;
        l.is_upper = upper;
        letters_.push_back(l);
    }

    // -------------------------------------------------------------------------
    // 3. Tự động nâng uơ / ưo -> ươ khi có thêm ký tự đằng sau (vd: duow + c -> dươc)
    // -------------------------------------------------------------------------
    if (!did_undo) {
        SyllableParts after_parts = parse_syllable();
        try_upgrade_uo_to_uow(after_parts);
    }

    // -------------------------------------------------------------------------
    // 4. Kiểm tra chính tả tiếng Việt & tự động khôi phục từ tiếng Anh
    // -------------------------------------------------------------------------
    if (did_undo) {
        // Khi người dùng chủ động gõ lặp để hoàn tác (vd: ass -> as, ddd -> dd, ww -> w, aaa -> aa)
        // Không gọi restore_to_raw ngay nếu chỉ là hoàn tác 1 chữ cái (như 'ww' -> 'w', khác raw 'ww'),
        // nhưng khóa nếu đã hoàn tác sang dạng không phải âm tiết tiếng Việt.
        std::u16string rendered = render_letters();
        // Trường hợp 'ww' -> 'w': cập nhật raw_keys_ sao cho khớp nếu cần restore sau này?
        // Giữ nguyên rendered và khóa nếu từ vừa trở nên không hợp lệ TV.
        if (!is_valid_vietnamese_prefix()) {
            locked_raw_ = true;
        }
        return make_diff_and_commit(rendered, ch);
    }

    if (config_.auto_restore_english && !is_valid_vietnamese_prefix()) {
        if (has_vietnamese_transform_) {
            return restore_to_raw(ch);
        }
        // Chưa từng biến đổi thành tiếng Việt -> khóa raw để các chữ sau không biến đổi nhầm (vd: "fix", "class", "status")
        locked_raw_ = true;
        return make_diff_and_commit(display_ + static_cast<char16_t>(static_cast<unsigned char>(ch)), ch);
    }

    std::u16string new_display = render_letters();
    return make_diff_and_commit(new_display, ch);
}

} // namespace wsly
