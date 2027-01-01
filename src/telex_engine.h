#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace wsly {

enum class TonePlacementStyle {
    Classic, // hòa, thúy, khỏe (dấu trên nguyên âm đầu với oa, oe, uy mở)
    Modern,  // hoà, thuý, khoẻ (dấu trên nguyên âm thứ 2 với oa, oe, uy mở)
};

struct AutoCorrectRule {
    std::u16string trigger;     // từ gõ sai / viết tắt (so khớp không phân biệt hoa thường)
    std::u16string replacement; // từ đúng thay thế
};

struct EngineConfig {
    TonePlacementStyle tone_style = TonePlacementStyle::Classic;
    bool allow_w_as_u_horn = true;
    bool auto_restore_english = true;
    bool keep_buffer_on_switch = true;
    bool enable_auto_correct = false;
    std::vector<AutoCorrectRule> auto_correct_rules;
};

struct KeyProcessResult {
    // True nếu ký tự vừa bấm làm thay đổi văn bản trên màn hình (cần chặn phím gốc + SendInput).
    // False nếu nên cho phím gốc đi qua thẳng (zero-latency pass-through).
    bool modified = false;
    size_t backspaces = 0;
    std::u16string replacement;
};

class TelexEngine {
public:
    TelexEngine() = default;

    void set_config(const EngineConfig& cfg) { config_ = cfg; }
    const EngineConfig& config() const { return config_; }

    void set_vietnamese_mode(bool enabled);
    bool is_vietnamese_mode() const { return vietnamese_mode_; }

    // Reset hoàn toàn bộ đệm từ hiện tại (khi bấm Space, Enter, Click chuột, đổi cửa sổ...).
    void reset();

    // Gọi khi người dùng tự bấm phím Backspace (cho phím BS đi qua, chỉ đồng bộ lại buffer).
    void on_user_backspace();

    // Gọi khi người dùng bấm Ctrl+Backspace (xóa nhanh 1 từ mà vẫn giữ lịch sử các từ trước).
    void on_user_ctrl_backspace();

    // Xử lý một ký tự chữ cái ASCII (A-Z, a-z).
    // Trả về hướng dẫn: pass-through (modified=false) hoặc minimal-diff replace (modified=true).
    KeyProcessResult process_alpha(char ch);

    // Kiểm tra sửa lỗi sai / gõ tắt khi kết thúc từ (Space, Enter, dấu câu...).
    // Nếu is_space == true: lưu từ vừa gõ vào lịch sử dòng để nếu người dùng Backspace
    // xóa dấu cách thì có thể tiếp tục bỏ dấu/sửa từ đó (vd: "lai " + BS + "j" -> "lại").
    // Nếu is_space == false: reset toàn bộ lịch sử dòng.
    KeyProcessResult check_auto_correct_on_boundary(bool is_space);

    // Dành cho debug / unit test
    const std::u16string& display_text() const { return display_; }
    const std::string& raw_text() const { return raw_keys_; }

private:
    enum class VowelMod : uint8_t {
        None = 0,
        Circumflex, // â, ê, ô
        Breve,      // ă
        Horn,       // ơ, ư
    };

    struct Letter {
        char base = 0;           // chữ thường ASCII: a-z
        bool is_upper = false;
        bool is_d_bar = false;   // true nếu là đ / Đ
        VowelMod mod = VowelMod::None;
        bool from_w = false;     // true nếu chữ 'ư' này được sinh trực tiếp từ phím 'w'
    };

    struct WordRecord {
        std::u16string display;
        std::string raw_keys;
        bool locked_raw = false;
        int trailing_spaces = 1;
    };

    EngineConfig config_{};
    bool vietnamese_mode_ = true;

    std::string raw_keys_;
    std::u16string display_;
    std::vector<Letter> letters_;
    int tone_ = 0; // 0: ngang, 1: sắc, 2: huyền, 3: hỏi, 4: ngã, 5: nặng

    bool locked_raw_ = false;
    bool undo_d_ = false;
    bool undo_circumflex_ = false;
    bool undo_w_ = false;
    bool undo_tone_ = false;
    bool has_vietnamese_transform_ = false;

    // Lịch sử các từ vừa gõ trên cùng dòng (phục vụ Space -> Backspace -> gõ tiếp dấu)
    std::vector<WordRecord> history_;

    void clear_current_word();

    KeyProcessResult make_diff_and_commit(const std::u16string& new_display, char input_ch);
    KeyProcessResult restore_to_raw(char input_ch);

    std::u16string render_letters() const;
    bool reparse_from_display();

    // Cấu trúc âm tiết tiếng Việt
    struct SyllableParts {
        size_t onset_end = 0;  // [0, onset_end) là phụ âm đầu
        size_t vowel_end = 0;  // [onset_end, vowel_end) là cụm nguyên âm
        // [vowel_end, letters_.size()) là phụ âm cuối
        bool valid_structure = false;
    };

    SyllableParts parse_syllable() const;
    int find_tone_vowel_index(const SyllableParts& parts) const;
    bool is_valid_vietnamese_prefix() const;
    bool try_upgrade_uo_to_uow(const SyllableParts& parts);

    // Helpers
    static bool is_vowel_base(char c);
    static char to_lower_ascii(char c);
    static bool is_upper_ascii(char c);
    static char16_t to_lower_vi(char16_t ch);
    static char16_t to_upper_vi(char16_t ch);
    static bool is_upper_vi(char16_t ch);
    static std::u16string to_lower_vi_str(const std::u16string& s);
    static std::u16string apply_casing(const std::u16string& source, const std::u16string& target);
    static char16_t encode_letter(const Letter& l, int tone);
    static bool decode_char16(char16_t ch, Letter& out_letter, int& out_tone);
    static std::u16string ascii_to_u16(const std::string& s);
};

} // namespace wsly
