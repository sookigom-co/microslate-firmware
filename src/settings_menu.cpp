#include "settings_menu.h"

#include "ble_keyboard.h"
#include "config.h"
#include "i18n.h"
#include "frontlight.h"
#include "screen_refresh.h"
#include "input_handler.h"   // editorMenu (the Shortcuts page)
#include "keyboard_layout.h"
#include "sleep/sleep_screen.h"
#include "spell/spell_service.h"
#include "update/fw_update.h"
#include "update/readers.h"
#include "update/update_notice.h"
#include "wifi_sync.h"

#include <cstdio>

// --- Shared UI state (defined in main.cpp and input_handler.cpp) ---
extern UIState currentState;
extern Orientation currentOrientation;
extern bool darkMode;
extern WritingMode writingMode;
extern FontSize fontSize;
extern bool newNotesMd;
extern bool showWordCount;
extern bool cleanMode;
extern int uiBarFocus;
extern int sleepPicSel;
extern bool sleepPicPreview;
extern bool sleepPicDeletePending;
extern int bluetoothDeviceSelection;
extern bool btShowAllDevices;
extern int pairedKeyboardSelection;
extern bool pairedForgetPending;
extern int myWordsSel;
extern bool myWordsRemovePending;
extern int layoutEdKey;
extern int layoutEdSlot;
extern bool layoutEdEntry;
extern char layoutEdMessage[96];
extern bool layoutEdConfirmAll;

namespace {

int wrap(int v, int dir, int n) { return (v + dir + n) % n; }

// ---- Value rows ----

void orientationValue(char* out, size_t n) {
  static constexpr StrId kNames[4] = {StrId::ORIENT_PORTRAIT, StrId::ORIENT_LAND_CW, StrId::ORIENT_INVERTED,
                                      StrId::ORIENT_LAND_CCW};
  snprintf(out, n, "%s", kOrientationLocked ? "Landscape (fixed)" : tr(kNames[static_cast<int>(currentOrientation) & 3]));
}
void orientationStep(int dir) { currentOrientation = static_cast<Orientation>(wrap(static_cast<int>(currentOrientation), dir, 4)); }

void darkModeValue(char* out, size_t n) { snprintf(out, n, "%s", tr(darkMode ? StrId::DARK : StrId::LIGHT)); }
void darkModeStep(int) { darkMode = !darkMode; }

void writingModeValue(char* out, size_t n) {
  static constexpr StrId kNames[3] = {StrId::MODE_NORMAL, StrId::MODE_TYPEWRITER, StrId::MODE_PAGINATION};
  snprintf(out, n, "%s", tr(kNames[static_cast<int>(writingMode) % 3]));
}
void writingModeStep(int dir) { writingMode = static_cast<WritingMode>(wrap(static_cast<int>(writingMode), dir, 3)); }

void fontSizeValue(char* out, size_t n) {
  static constexpr StrId kNames[3] = {StrId::SIZE_SMALL, StrId::SIZE_MEDIUM, StrId::SIZE_LARGE};
  snprintf(out, n, "%s", tr(kNames[static_cast<int>(fontSize) % 3]));
}
void fontSizeStep(int dir) { fontSize = static_cast<FontSize>(wrap(static_cast<int>(fontSize), dir, 3)); }

void newNotesValue(char* out, size_t n) { snprintf(out, n, "%s", newNotesMd ? ".md" : ".txt"); }
void newNotesStep(int) { newNotesMd = !newNotesMd; }

void spellcheckValue(char* out, size_t n) { snprintf(out, n, "%s", spellsvc::langLabel(spellLang)); }
void spellcheckStep(int dir) { spellLang = static_cast<uint8_t>(wrap(spellLang, dir, spellsvc::kLangCount)); }   // Off / US / UK

void autocorrectValue(char* out, size_t n) { snprintf(out, n, "%s", autocorrectOn ? "On" : "Off"); }
void autocorrectStep(int) { autocorrectOn = !autocorrectOn; }

void layoutValue(char* out, size_t n) {
  // A file with mistakes says so; the details are in /.config/microslate/layout-problems.txt.
  if (keyboardLayoutProblems() > 0) snprintf(out, n, tr(StrId::LAYOUT_PROBLEMS_FMT), keyboardLayoutShortName());
  else snprintf(out, n, "%s", keyboardLayoutName());
}
void layoutStep(int dir) { dir > 0 ? keyboardLayoutNext() : keyboardLayoutPrev(); }

void blePowerValue(char* out, size_t n) { snprintf(out, n, "%s", getBleTxPowerLabel()); }
void blePowerStep(int dir) { cycleBleTxPower(dir); }   // more or less power, adjustable in place

void frontlightValue(char* out, size_t n) { snprintf(out, n, "%s", light::label()); }
void frontlightStep(int dir) { light::cycle(dir); }

void refreshValue(char* out, size_t n) { snprintf(out, n, "%s", refresh::label()); }
void refreshStep(int dir) { refresh::cycle(dir); }

void wordCountValue(char* out, size_t n) { snprintf(out, n, "%s", tr(showWordCount ? StrId::SHOWN : StrId::HIDDEN)); }
void wordCountStep(int) { showWordCount = !showWordCount; }

void focusValue(char* out, size_t n) { snprintf(out, n, "%s", tr(cleanMode ? StrId::VALUE_ON : StrId::VALUE_OFF)); }
void focusStep(int) { cleanMode = !cleanMode; }

void languageValue(char* out, size_t n) { snprintf(out, n, "%s", languageName(getLanguage())); }
void languageStep(int) { setLanguage(languageNext(getLanguage())); }

// ---- Rows that open a screen ----

void bluetoothValue(char* out, size_t n) { snprintf(out, n, "%s", tr(isKeyboardConnected() ? StrId::CONNECTED : StrId::NOT_CONNECTED)); }
void bluetoothOpen() {
  bluetoothDeviceSelection = 0;
  btShowAllDevices = false;   // filtered by default (see the note at its definition)
  currentState = UIState::BLUETOOTH_SETTINGS;
}

void pairedValue(char* out, size_t n) {
  const int count = getPairedKeyboardCount();
  if (count == 0) snprintf(out, n, "%s", tr(StrId::NONE));
  else if (count == 1) snprintf(out, n, "%s", tr(StrId::ONE_KEYBOARD));
  else snprintf(out, n, tr(StrId::KEYBOARDS_FMT), count);
}
void pairedOpen() {
  pairedKeyboardSelection = 0;
  pairedForgetPending = false;
  currentState = UIState::PAIRED_KEYBOARDS;
}

void layoutEditValue(char* out, size_t n) {
  const int changed = keyboardLayoutChangedCount();
  if (changed > 0) snprintf(out, n, tr(StrId::KEYS_CHANGED_FMT), changed);
}
void layoutEditOpen() {
  layoutEdKey = -1;
  layoutEdSlot = 0;
  layoutEdEntry = false;
  layoutEdMessage[0] = '\0';
  layoutEdConfirmAll = false;
  currentState = UIState::LAYOUT_EDITOR;
}

void sleepScreenValue(char* out, size_t n) { snprintf(out, n, "%s", sleepscr::choiceLabel().c_str()); }
void sleepScreenOpen() {
  sleepscr::refresh();
  // Open on the row in use.
  const sleepscr::Choice ch = sleepscr::choice();
  sleepPicSel = ch == sleepscr::Choice::Random ? 1 : 0;
  for (int i = 0; ch == sleepscr::Choice::Picture && i < sleepscr::count(); i++)
    if (sleepscr::isChosen(i)) sleepPicSel = i + 2;
  sleepPicPreview = false;
  sleepPicDeletePending = false;
  currentState = UIState::SLEEP_PICTURES;
}

void myWordsValue(char* out, size_t n) {
  const int count = spellsvc::ownCount();
  if (count == 1) snprintf(out, n, "1 word");
  else snprintf(out, n, "%d words", count);
}
void myWordsOpen() {
  myWordsSel = 0;
  myWordsRemovePending = false;
  currentState = UIState::MY_WORDS;
}

void shortcutsOpen() { editorMenu = 2; }

// Check for updates found a newer release: the row says so (the value column is short, so no full sentence).
void updateValue(char* out, size_t n) {
  if (updnotice::firmware()[0]) snprintf(out, n, "Update: v%s", updnotice::firmware());
  else snprintf(out, n, "v%s", fwupdate::version());
}
void updateOpen() { fwupdate::open(); }

void readerValue(char* out, size_t n) { readers::settingValue(out, n); }
void readerOpen() { readers::open(); }

void checkUpdatesValue(char* out, size_t n) { snprintf(out, n, "%s", updnotice::enabled ? "On" : "Off"); }
void checkUpdatesStep(int) { updnotice::enabled = !updnotice::enabled; }

// ---- The table ----

bool always() { return true; }
bool hasSpellcheck() { return spellsvc::available(); }   // builds with the word list (S3 boards)
bool hasFrontlight() { return light::present(); }        // X4 Pro
bool hasRefreshChoice() { return refresh::present(); }   // E1001

struct Setting {
  StrId label;
  bool (*shown)();                       // whether this device has the row
  void (*value)(char* out, size_t n);    // the value on the right; nullptr: none
  void (*step)(int dir);                 // Value rows
  void (*open)();                        // Opens rows
};

constexpr Setting kWritingMode = {StrId::SET_WRITING_MODE, always, writingModeValue, writingModeStep, nullptr};
constexpr Setting kFontSize = {StrId::SET_FONT_SIZE, always, fontSizeValue, fontSizeStep, nullptr};
constexpr Setting kSpellcheck = {StrId::SET_SPELLCHECK, hasSpellcheck, spellcheckValue, spellcheckStep, nullptr};
constexpr Setting kAutocorrect = {StrId::SET_AUTOCORRECT, hasSpellcheck, autocorrectValue, autocorrectStep, nullptr};
constexpr Setting kLayout = {StrId::SET_LAYOUT, always, layoutValue, layoutStep, nullptr};

constexpr Setting kEditor[] = {
    kWritingMode,
    kFontSize,
    {StrId::SET_NEW_NOTES, always, newNotesValue, newNotesStep, nullptr},
    kSpellcheck,
    kAutocorrect,
    {StrId::SET_MY_WORDS, hasSpellcheck, myWordsValue, nullptr, myWordsOpen},
};
constexpr Setting kBluetooth[] = {
    {StrId::SET_BLUETOOTH, always, bluetoothValue, nullptr, bluetoothOpen},
    {StrId::SET_PAIRED, always, pairedValue, nullptr, pairedOpen},
    {StrId::SET_BLE_POWER, always, blePowerValue, blePowerStep, nullptr},
};
constexpr Setting kKeyboard[] = {
    kLayout,
    {StrId::SET_EDIT_LAYOUT, always, layoutEditValue, nullptr, layoutEditOpen},
};
constexpr Setting kDisplay[] = {
    {StrId::SET_ORIENTATION, always, orientationValue, orientationStep, nullptr},
    {StrId::SET_DARK_MODE, always, darkModeValue, darkModeStep, nullptr},
    {StrId::SLEEP_SCREEN, always, sleepScreenValue, nullptr, sleepScreenOpen},
    {StrId::SET_LANGUAGE, always, languageValue, languageStep, nullptr},
    {StrId::SET_FRONTLIGHT, hasFrontlight, frontlightValue, frontlightStep, nullptr},
    {StrId::SET_REFRESH, hasRefreshChoice, refreshValue, refreshStep, nullptr},
};

// The editor menu (Ctrl+M): the writing settings, and the Shortcuts page.
constexpr Setting kEditorMenu[] = {
    kWritingMode,
    kFontSize,
    {StrId::SET_WORD_COUNT, always, wordCountValue, wordCountStep, nullptr},
    {StrId::SET_FOCUS_MODE, always, focusValue, focusStep, nullptr},
    kLayout,
    kSpellcheck,
    kAutocorrect,
    {StrId::SHORTCUTS, always, nullptr, nullptr, shortcutsOpen},
};

// The Wi-Fi tab's last row, under "+ Add a network".
constexpr Setting kUpdate = {StrId::SET_FW_UPDATE, always, updateValue, nullptr, updateOpen};
// Under it on devices with reader builds (dual boot).
constexpr Setting kReader = {StrId::SET_READER, readers::supported, readerValue, nullptr, readerOpen};
// The last row: the daily check (on by default; it only runs with a saved network).
constexpr Setting kCheckUpdates = {StrId::SET_CHECK_UPDATES, fwupdate::supported, checkUpdatesValue, checkUpdatesStep, nullptr};

struct Tab {
  StrId name;
  const Setting* rows;   // nullptr: the Wi-Fi tab, built from the saved networks
  int count;
};

template <size_t N>
constexpr Tab tab(StrId name, const Setting (&rows)[N]) { return {name, rows, static_cast<int>(N)}; }

constexpr Tab kTabs[kSettingsTabCount] = {
    tab(StrId::TAB_EDITOR, kEditor), {StrId::TAB_WIFI, nullptr, 0}, tab(StrId::TAB_BLUETOOTH, kBluetooth),
    tab(StrId::TAB_KEYBOARD, kKeyboard), tab(StrId::TAB_DISPLAY, kDisplay),
};

// The entry shown at `row` of a list (rows a device does not have are skipped), and how many are shown.
const Setting* shownRow(const Setting* rows, int count, int row) {
  for (int i = 0; rows && row >= 0 && i < count; i++)
    if (rows[i].shown() && row-- == 0) return &rows[i];
  return nullptr;
}
int shownCount(const Setting* rows, int count) {
  int n = 0;
  for (int i = 0; rows && i < count; i++) n += rows[i].shown() ? 1 : 0;
  return n;
}

// The Wi-Fi tab's rows are the saved networks and Add a network; only its last rows (Firmware update, Reader, Check
// for updates) are Settings.
constexpr const Setting* kWifiSettings[] = {&kUpdate, &kReader, &kCheckUpdates};

const Setting* rowSetting(int tab, int row) {
  if (tab == kSettingsTabWifi) {
    int at = wifiSavedCount() + 1;
    for (const Setting* s : kWifiSettings) {
      if (!s->shown()) continue;
      if (row == at++) return s;
    }
    return nullptr;
  }
  if (tab < 0 || tab >= kSettingsTabCount) return nullptr;
  return shownRow(kTabs[tab].rows, kTabs[tab].count, row);
}

constexpr int kEditorMenuCount = static_cast<int>(sizeof(kEditorMenu) / sizeof(kEditorMenu[0]));

}  // namespace

const char* settingsTabName(int tab) { return (tab >= 0 && tab < kSettingsTabCount) ? tr(kTabs[tab].name) : ""; }

int settingsTabRows(int tab) {
  // Saved networks, Add a network, Firmware update (, Reader, Check for updates).
  if (tab == kSettingsTabWifi) {
    int n = wifiSavedCount() + 1;
    for (const Setting* s : kWifiSettings) n += s->shown() ? 1 : 0;
    return n;
  }
  if (tab < 0 || tab >= kSettingsTabCount) return 0;
  return shownCount(kTabs[tab].rows, kTabs[tab].count);
}

SettingKind settingKind(int tab, int row) {
  if (tab == kSettingsTabWifi) {
    if (row < 0 || row >= settingsTabRows(tab)) return SettingKind::None;
    if (row < wifiSavedCount()) return SettingKind::SavedWifi;
    if (row == wifiSavedCount()) return SettingKind::AddWifi;
  }
  const Setting* s = rowSetting(tab, row);
  if (!s) return SettingKind::None;
  return s->open ? SettingKind::Opens : SettingKind::Value;
}

const char* settingLabel(int tab, int row) {
  switch (settingKind(tab, row)) {
    case SettingKind::SavedWifi: return wifiSavedSsid(row);
    case SettingKind::AddWifi: return tr(StrId::ADD_NETWORK_ROW);
    case SettingKind::None: return "";
    default: return tr(rowSetting(tab, row)->label);
  }
}

void settingValue(int tab, int row, char* out, size_t size) {
  if (size == 0) return;
  out[0] = '\0';
  switch (settingKind(tab, row)) {
    case SettingKind::SavedWifi:
      if (wifiSavedConnected(row)) snprintf(out, size, "%s", tr(StrId::CONNECTED));
      else if (wifiSavedPreferred(row) && wifiSavedCount() > 1) snprintf(out, size, "%s", tr(StrId::TRIED_FIRST));
      break;
    case SettingKind::Value:
    case SettingKind::Opens: {
      const Setting* s = rowSetting(tab, row);
      if (s->value) s->value(out, size);
      break;
    }
    default: break;
  }
}

void settingStep(int tab, int row, int dir) {
  if (settingKind(tab, row) == SettingKind::Value) rowSetting(tab, row)->step(dir > 0 ? 1 : -1);
}

void settingOpen(int tab, int row) {
  const SettingKind kind = settingKind(tab, row);
  if (kind == SettingKind::Opens) {
    uiBarFocus = -1;
    rowSetting(tab, row)->open();
  } else if (kind == SettingKind::AddWifi) {
    wifiAddStart();   // the scan list; joining a network saves it and comes back here
    if (isWifiSyncActive()) currentState = UIState::WIFI_SYNC;
  }
}

int settingWifiIndex(int tab, int row) { return settingKind(tab, row) == SettingKind::SavedWifi ? row : -1; }

// ---- The editor menu (Ctrl+M) ----

int editorMenuRows() { return shownCount(kEditorMenu, kEditorMenuCount); }

bool editorMenuOpensPage(int row) {
  const Setting* s = shownRow(kEditorMenu, kEditorMenuCount, row);
  return s && s->open;
}

const char* editorMenuLabel(int row) {
  const Setting* s = shownRow(kEditorMenu, kEditorMenuCount, row);
  return s ? tr(s->label) : "";
}

void editorMenuValue(int row, char* out, size_t size) {
  if (size == 0) return;
  out[0] = '\0';
  const Setting* s = shownRow(kEditorMenu, kEditorMenuCount, row);
  if (s && s->value) s->value(out, size);
}

void editorMenuChange(int row, int dir) {
  const Setting* s = shownRow(kEditorMenu, kEditorMenuCount, row);
  if (!s) return;
  if (s->open) s->open();
  else s->step(dir > 0 ? 1 : -1);
}
