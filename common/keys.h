// The clocks' keyboard: numbers always on top, a real Shift key, and every character a Wi-Fi password can have.
#pragma once
#include <cstring>
#include <functional>
#include <string>
#include <lvgl.h>

namespace fam {

enum Keys { LETTERS, SHIFTED, CAPS, SYMBOLS };

class Keyboard {
 public:
  std::function<void()> done, cancel;

  void attach(lv_obj_t *keys, lv_obj_t *box) {
    if (this->keys_ != nullptr) return;
    this->keys_ = keys;
    this->box_ = box;
    lv_obj_remove_event_cb(keys, lv_keyboard_def_event_cb);
    lv_obj_set_style_pad_row(keys, 5, LV_PART_MAIN);
    lv_obj_set_style_pad_column(keys, 5, LV_PART_MAIN);
    lv_obj_add_event_cb(keys, [](lv_event_t *e) { ((Keyboard *) lv_event_get_user_data(e))->pressed_(); },
                        LV_EVENT_VALUE_CHANGED, this);
    build_(lower_, "qwertyuiop", "asdfghjkl", "zxcvbnm", "Shift", "Symbols");
    build_(upper_, "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", "Shift", "Symbols");
    build_(caps_, "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM", "CAPS", "Symbols");
    build_(symbols_, "!\"#$%&'()*+", ",-./:;<=>?@", "[\\]^_`{|}~", nullptr, "Letters");
    lv_keyboard_set_map(keys, LV_KEYBOARD_MODE_TEXT_LOWER, lower_.map, lower_.ctrl);
    lv_keyboard_set_map(keys, LV_KEYBOARD_MODE_TEXT_UPPER, upper_.map, upper_.ctrl);
    lv_keyboard_set_map(keys, LV_KEYBOARD_MODE_USER_1, caps_.map, caps_.ctrl);
    lv_keyboard_set_map(keys, LV_KEYBOARD_MODE_SPECIAL, symbols_.map, symbols_.ctrl);
  }
  // Names and sentences start with a capital; passwords don't.
  void start(bool capital) { this->show_(capital ? SHIFTED : LETTERS); }
  Keys showing() const { return this->now_; }

  // One key, by its label. Also what the tests press.
  void press(const char *label) {
    std::string k = label;
    if (k == "Shift") this->show_(this->now_ == SHIFTED ? CAPS : SHIFTED);
    else if (k == "CAPS" || k == "Letters") this->show_(LETTERS);
    else if (k == "Symbols") this->show_(SYMBOLS);
    else if (k == "Done") { if (this->done) this->done(); }
    else if (k == "Cancel") { if (this->cancel) this->cancel(); }
    else if (k == LV_SYMBOL_BACKSPACE) lv_textarea_delete_char(this->box_);
    else {
      lv_textarea_add_text(this->box_, k == "Space" ? " " : k.c_str());
      if (this->now_ == SHIFTED && lv_strlen(label) == 1 && label[0] >= 'A' && label[0] <= 'Z') this->show_(LETTERS);
    }
  }

 protected:
  struct Layout {
    char text[52][2];
    const char *map[64];
    lv_buttonmatrix_ctrl_t ctrl[56];
    int keys{0}, cells{0}, chars{0};
  };
  static void add_(Layout &l, const char *label, int width, int flags = 0) {
    l.map[l.cells++] = label;
    l.ctrl[l.keys++] = (lv_buttonmatrix_ctrl_t) (width | flags);
  }
  static void row_(Layout &l, const char *chars, int width) {
    for (; *chars; chars++) {
      char *t = l.text[l.chars++];
      t[0] = *chars; t[1] = 0;
      add_(l, t, width);
    }
  }
  static void build_(Layout &l, const char *a, const char *b, const char *c, const char *shift, const char *other) {
    const int once = LV_BUTTONMATRIX_CTRL_NO_REPEAT, lit = LV_BUTTONMATRIX_CTRL_CHECKED;
    row_(l, "1234567890", 2); l.map[l.cells++] = "\n";
    row_(l, a, 2); l.map[l.cells++] = "\n";
    row_(l, b, 2); l.map[l.cells++] = "\n";
    if (shift != nullptr) add_(l, shift, 3, once | (a[0] == 'Q' ? lit : 0));
    row_(l, c, 2);
    add_(l, LV_SYMBOL_BACKSPACE, 3); l.map[l.cells++] = "\n";
    add_(l, other, 4, once); add_(l, "Cancel", 3, once); add_(l, "Space", 5); add_(l, "Done", 4, once | lit);
    l.map[l.cells] = "";
  }
  void show_(Keys which) {
    this->now_ = which;
    lv_keyboard_set_mode(this->keys_, which == LETTERS ? LV_KEYBOARD_MODE_TEXT_LOWER
                                      : which == SHIFTED ? LV_KEYBOARD_MODE_TEXT_UPPER
                                      : which == CAPS ? LV_KEYBOARD_MODE_USER_1 : LV_KEYBOARD_MODE_SPECIAL);
  }
  void pressed_() {
    uint32_t n = lv_buttonmatrix_get_selected_button(this->keys_);
    if (n == LV_BUTTONMATRIX_BUTTON_NONE) return;
    const char *label = lv_buttonmatrix_get_button_text(this->keys_, n);
    if (label != nullptr) this->press(label);
  }

  lv_obj_t *keys_{nullptr}, *box_{nullptr};
  Keys now_{LETTERS};
  Layout lower_, upper_, caps_, symbols_;
};

inline Keyboard keyboard;

}  // namespace fam
