#pragma once

#include <cstddef>
#include <cstdint>

// UI language, saved as the UI setting "lang".
enum class Language : uint8_t { ENGLISH = 0, KOREAN = 1 };
static constexpr int LANGUAGE_COUNT = 2;

// Every translated UI string: X(ID, English, Korean). IDs ending in _FMT are printf formats with the same arguments.
#define I18N_STRINGS(X) \
  /* shared words */ \
  X(BACK,                "Back",            "뒤로") \
  X(CANCEL,              "Cancel",          "취소") \
  X(DELETE,              "Delete",          "삭제") \
  X(FORGET,              "Forget",          "삭제") \
  X(ADD,                 "Add",             "추가") \
  X(SCAN,                "Scan",            "검색") \
  X(TRY_AGAIN,           "Try again",       "다시 시도") \
  X(CONNECTED,           "Connected",       "연결됨") \
  X(NOT_CONNECTED,       "Not connected",   "연결 안 됨") \
  X(CONNECTING,          "Connecting...",   "연결 중...") \
  X(SCANNING,            "Scanning...",     "검색 중...") \
  X(CONNECTION_FAILED,   "Connection failed", "연결 실패") \
  X(NO_WIFI,             "No Wi-Fi",        "Wi-Fi 없음") \
  X(CONNECTING_WIFI,     "Connecting to Wi-Fi...", "Wi-Fi 연결 중...") \
  X(NOTES,               "Notes",           "노트") \
  X(SETTINGS,            "Settings",        "설정") \
  X(SYNC,                "Sync",            "동기화") \
  X(TRANSFER,            "Transfer",        "전송") \
  X(SD_CARD_REMOVED,     "SD card removed", "SD 카드 빠짐") \
  X(SAVE_SD_FAILED,      "Could not save to the SD card", "SD 카드에 저장하지 못했습니다") \
  X(HINT_SELECT_ANY_FMT, "Select: %s    Any other key: %s", "선택: %s    다른 키: %s") \
  X(HINT_BACK_EXIT,      "Back: Exit",      "뒤로: 나가기") \
  X(HINT_SELECT_EXIT_FMT, "Select: %s    Back: Exit", "선택: %s    뒤로: 나가기") \
  X(HINT_SELECT_DOWN_EXIT_FMT, "Select: %s   Down: %s   Back: Exit", "선택: %s  아래: %s  뒤로: 나가기") \
  /* main menu */ \
  X(KB_CONNECTED,        "KB Connected",    "키보드 연결됨") \
  X(KB_DISCONNECTED,     "KB Disconnected", "키보드 연결 안 됨") \
  X(CLOUD_SYNCING_FMT,   "%s syncing",      "%s 동기화 중") \
  /* notes list */ \
  X(DELETE_NOTES,        "Delete notes",    "노트 삭제") \
  X(DELETE_THIS_NOTE,    "Delete this note?", "이 노트를 삭제할까요?") \
  X(DELETE_N_NOTES_FMT,  "Delete %d notes?", "노트 %d개를 삭제할까요?") \
  X(NOTE_AND_MORE_FMT,   "%s and %d more",  "%s 외 %d개") \
  X(CANNOT_UNDO,         "This cannot be undone.", "되돌릴 수 없습니다.") \
  X(HINT_SELECT_SEVERAL, "Space: select several notes", "Space: 노트 여러 개 고르기") \
  X(NEW_NOTE_ROW,        "+  New note",     "+  새 노트") \
  X(NO_SD_CARD_NOTES,    "No SD card found. Insert one to see your notes.", "SD 카드 없음. 넣으면 노트가 보입니다.") \
  X(NO_NOTES_YET,        "No notes yet. Tap New note to start writing.", "노트가 없습니다. 새 노트로 시작하세요.") \
  X(HINT_DELETE_MODE_FMT, "Enter tick   Back: delete ticked (%d)   Ctrl+A all", "Enter 표시  뒤로: 삭제 (%d)  Ctrl+A 전체") \
  X(HINT_NOTE_KEYS,      "Enter open   Hold/Space select   Delete   Ctrl+N rename   Ctrl+T transfer   Esc back", "Enter 열기  길게/Space 고르기  Delete  Ctrl+N 이름  Ctrl+T 전송  Esc 뒤로") \
  X(HINT_NEW_NOTE_KEYS,  "Enter new note   Esc back", "Enter 새 노트   Esc 뒤로") \
  /* editor */ \
  X(NOTE_FULL,           "Note full",       "노트 가득 참") \
  X(NO_SD_CARD,          "No SD card",      "SD 카드 없음") \
  X(WORD_ONE,            "1 word",          "1단어") \
  X(WORDS_FMT,           "%d words",        "%d단어") \
  X(PAGE_FMT,            "Pg %d/%d",        "%d/%d쪽") \
  X(FIND_FMT,            "Find: %s",        "찾기: %s") \
  X(HINT_FIND,           "Enter:Next Esc:Close", "Enter:다음 Esc:닫기") \
  X(EDITOR,              "Editor",          "편집기") \
  X(HINT_EDITOR_MENU,    "Up/Down pick, Select changes, Back closes", "위/아래: 고르기, 선택: 바꾸기, 뒤로: 닫기") \
  X(SHORTCUTS,           "Shortcuts",       "단축키") \
  X(SC_THIS_MENU,        "This menu",       "이 메뉴") \
  X(SC_SAVE,             "Save",            "저장") \
  X(SC_UNDO,             "Undo",            "실행 취소") \
  X(SC_REDO,             "Redo (or Ctrl+Shift+Z)", "다시 실행") \
  X(SC_SELECT_ALL,       "Select all",      "모두 선택") \
  X(SC_CLIPBOARD,        "Copy, cut, paste", "복사/자르기/붙임") \
  X(SC_FIND,             "Find",            "찾기") \
  X(SC_RENAME,           "Rename the note", "노트 이름 바꾸기") \
  X(SC_TYPEWRITER,       "Typewriter mode", "타자기 모드") \
  X(SC_PAGINATION,       "Pagination mode", "페이지 모드") \
  X(SC_FOCUS,            "Focus mode",      "집중 모드") \
  X(SC_WORD_COUNT,       "Word count",      "단어 수") \
  X(SC_NEXT_LAYOUT,      "Next keyboard layout", "다음 키보드 배열") \
  X(SC_SHIFT_ARROWS,     "Shift+arrows",    "Shift+방향키") \
  X(SC_SELECT_TEXT,      "Select text",     "글 선택") \
  X(SC_INDENT,           "Indent",          "들여쓰기") \
  X(SC_TRANSFER_EXIT,    "Transfer or exit", "전송 또는 나가기") \
  X(SC_HANGUL,           "Hangul / English", "한글 / 영어") \
  X(SC_SPELLING,         "Spelling suggestions", "Spelling suggestions") \
  X(HINT_SHORTCUTS_BACK, "Back returns to the menu", "뒤로: 메뉴로 돌아가기") \
  X(EXIT,                "Exit",            "나가기") \
  X(HINT_EXIT_PROMPT,    "Select picks, Back exits", "선택: 고르기   뒤로: 나가기") \
  X(NOTE_NOT_SAVED,      "Note not saved",  "노트 저장 안 됨") \
  X(PUT_SD_BACK,         "Put the SD card back", "SD 카드를 다시 넣으세요") \
  X(SD_DID_NOT_SAVE,     "The SD card did not save it", "SD 카드에 저장되지 않았습니다") \
  X(SD_GONE_BODY,        "Your note is kept in memory for now and\nsaves as soon as the card is back.\n\nEverything written since the card was\nremoved is lost if the device turns off.", "노트는 지금 메모리에 있고,\n카드를 다시 넣으면 바로 저장됩니다.\n\n카드를 뺀 뒤에 쓴 글은\n기기가 꺼지면 사라집니다.") \
  X(SD_FAILED_BODY,      "Your note is kept in memory for now.\nThe card may be full or failing: free\nsome space, then save again (Ctrl+S).\n\nUnsaved text is lost if the device turns off.", "노트는 지금 메모리에 있습니다.\n카드가 가득 찼거나 고장일 수 있습니다.\n공간을 비운 뒤 다시 저장하세요 (Ctrl+S).\n\n저장하지 않은 글은 꺼지면 사라집니다.") \
  X(SD_POWER_AGAIN,      "Hold the power button again to turn off\nanyway. That text will be lost.", "전원 버튼을 다시 길게 누르면 꺼집니다.\n그 글은 사라집니다.") \
  X(SD_BACK_AGAIN,       "Hold Back again to restart\nanyway. That text will be lost.", "뒤로 버튼을 다시 길게 누르면\n다시 시작합니다. 그 글은 사라집니다.") \
  X(SD_ANY_BUTTON,       "Press any button to go back to writing.", "아무 버튼이나 누르면 쓰기로 돌아갑니다.") \
  /* note title */ \
  X(NOTE_TITLE,          "Note title",      "노트 제목") \
  X(TYPE_TITLE,          "Type the title on a Bluetooth keyboard.", "블루투스 키보드로 제목을 입력하세요.") \
  X(SAVE_AS_MD_KEYS,     "Enter saves as .md. Up/Down: .txt", "Enter: .md로 저장  위/아래: .txt") \
  X(SAVE_AS_TXT_KEYS,    "Enter saves as .txt. Up/Down: .md", "Enter: .txt로 저장  위/아래: .md") \
  /* sleep screen */ \
  X(SLEEP_SCREEN,        "Sleep screen",    "절전 화면") \
  X(SLEEP_DELETE_KEYS_FMT, "Delete %s?  Select: Delete  Back: Cancel", "%s 삭제?  선택: 삭제  뒤로: 취소") \
  X(SLEEP_IN_USE_FMT,    "%s, in use",      "%s, 사용 중") \
  X(SLEEP_USE_KEYS_FMT,  "%s  Select: Use", "%s  선택: 사용") \
  X(PICTURE_UNREADABLE,  "This picture could not be read.", "이 그림을 읽을 수 없습니다.") \
  X(SLEEP_CHECKED_SHOWS, "The checked one shows while the MicroSlate sleeps.", "체크한 그림이 절전 중에 보입니다.") \
  X(DELETE_THIS_PICTURE, "Delete this picture?", "이 그림을 삭제할까요?") \
  X(SLEEP_STOCK,         "Stock",           "기본") \
  X(SLEEP_RANDOM_ROW,    "Random (from my pictures)", "무작위 (내 그림에서)") \
  X(SLEEP_RANDOM,        "Random",          "무작위") \
  X(ADD_PICTURE_ROW,     "+  Add a picture", "+  그림 추가") \
  X(NEEDS_TWO_PICTURES,  "needs 2 pictures", "그림 2개 필요") \
  X(PICTURE_FMT,         "Picture %d",      "그림 %d") \
  X(ASLEEP,              "Asleep",          "절전 중") \
  X(HOLD_POWER,          "Hold Power to wake", "전원 버튼을 길게 눌러 깨우기") \
  /* settings */ \
  X(TAB_EDITOR,          "Editor",          "편집기") \
  X(TAB_WIFI,            "Wi-Fi",           "Wi-Fi") \
  X(TAB_BLUETOOTH,       "Bluetooth",       "BT") \
  X(TAB_KEYBOARD,        "Keyboard",        "키보드") \
  X(TAB_DISPLAY,         "Display",         "화면") \
  X(SET_WRITING_MODE,    "Writing mode",    "쓰기 모드") \
  X(SET_FONT_SIZE,       "Font size",       "글자 크기") \
  X(SET_NEW_NOTES,       "New notes",       "새 노트") \
  X(SET_BLUETOOTH,       "Bluetooth",       "블루투스") \
  X(SET_PAIRED,          "Paired keyboards", "등록된 키보드") \
  X(SET_BLE_POWER,       "BLE power",       "BLE 출력") \
  X(SET_LAYOUT,          "Keyboard layout", "키보드 배열") \
  X(SET_EDIT_LAYOUT,     "Edit keyboard layout", "키보드 배열 편집") \
  X(SET_ORIENTATION,     "Orientation",     "화면 방향") \
  X(SET_DARK_MODE,       "Dark mode",       "다크 모드") \
  X(SET_LANGUAGE,        "Language (언어)", "언어 (Language)") \
  X(SET_WORD_COUNT,      "Word count",      "단어 수") \
  X(SET_FOCUS_MODE,      "Focus mode",      "집중 모드") \
  X(SET_FW_UPDATE,       "Firmware update", "펌웨어 업데이트") \
  X(ADD_NETWORK_ROW,     "+  Add a network", "+  네트워크 추가") \
  X(ORIENT_PORTRAIT,     "Portrait",        "세로") \
  X(ORIENT_LAND_CW,      "Landscape CW",    "가로 시계") \
  X(ORIENT_INVERTED,     "Inverted",        "세로 반전") \
  X(ORIENT_LAND_CCW,     "Landscape CCW",   "가로 반시계") \
  X(DARK,                "Dark",            "어두움") \
  X(LIGHT,               "Light",           "밝음") \
  X(MODE_NORMAL,         "Normal",          "일반") \
  X(MODE_TYPEWRITER,     "Typewriter",      "타자기") \
  X(MODE_PAGINATION,     "Pagination",      "페이지") \
  X(SIZE_SMALL,          "Small",           "작게") \
  X(SIZE_MEDIUM,         "Medium",          "보통") \
  X(SIZE_LARGE,          "Large",           "크게") \
  X(VALUE_ON,            "On",              "켬") \
  X(VALUE_OFF,           "Off",             "끔") \
  X(SHOWN,               "Shown",           "표시") \
  X(HIDDEN,              "Hidden",          "숨김") \
  X(NONE,                "None",            "없음") \
  X(ONE_KEYBOARD,        "1 keyboard",      "키보드 1개") \
  X(KEYBOARDS_FMT,       "%d keyboards",    "키보드 %d개") \
  X(KEYS_CHANGED_FMT,    "%d changed",      "%d개 바뀜") \
  X(LAYOUT_PROBLEMS_FMT, "%s (see problems)", "%s (오류 있음)") \
  X(BLE_TX_BATTERY,      " (Battery)",      " (절전)") \
  X(BLE_TX_MAX,          " (Max)",          " (최대)") \
  X(TRIED_FIRST,         "Tried first",     "먼저 연결") \
  X(FORGET_IT,           "Forget it?",      "삭제할까요?") \
  X(NO_SAVED_NETWORKS,   "No saved networks yet. Sync and Transfer use the ones added here.", "저장된 Wi-Fi 없음. 여기서 추가하세요.") \
  /* rows this device may not show: English in both */ \
  X(SET_SPELLCHECK,      "Spellcheck",      "Spellcheck") \
  X(SET_AUTOCORRECT,     "Autocorrect",     "Autocorrect") \
  X(SET_MY_WORDS,        "My words",        "My words") \
  X(SET_FRONTLIGHT,      "Frontlight",      "Frontlight") \
  X(SET_REFRESH,         "Refresh",         "Refresh") \
  X(SET_READER,          "Reader",          "Reader") \
  X(SET_CHECK_UPDATES,   "Check for updates", "Check for updates") \
  /* bluetooth */ \
  X(BT_CONNECTED_KB,     "Connected to keyboard", "키보드에 연결됨") \
  X(BT_SCANNING,         "Scanning for devices", "기기 검색 중") \
  X(BT_UNAVAILABLE,      "Bluetooth did not start: restart the device", "블루투스 시작 실패. 기기를 다시 켜세요") \
  X(PAIRING_CODE,        "PAIRING CODE",    "페어링 코드") \
  X(TYPE_PAIRING_CODE,   "Type this code on your keyboard, then press Enter on it", "키보드로 이 코드를 치고 Enter를 누르세요") \
  X(SEARCHING_FMT,       "Searching%s",     "검색 중%s") \
  X(FOUND_FMT,           "Found: %d",       "찾음: %d") \
  X(PAIRED_FMT,          "Paired: %s",      "등록: %s") \
  X(DEVICES_FMT,         "Devices: %d",     "기기: %d") \
  X(KEYBOARDS_COUNT_FMT, "Keyboards: %d",   "키보드: %d") \
  X(DEVICES_OF_FMT,      "Devices: %d of %d", "기기: %d / %d") \
  X(SHOW_OTHER_FMT,      "Show other devices (%d)", "다른 기기 보기 (%d)") \
  X(SHOW_KB_ONLY,        "Show keyboards only", "키보드만 보기") \
  X(HIDE_UNNAMED,        "Hide unnamed devices", "이름 없는 기기 숨기기") \
  X(LOOKING_FOR_KB,      "Looking for keyboards...", "키보드를 찾는 중...") \
  X(PAIRING_MODE,        "Put your keyboard in pairing mode", "키보드를 페어링 모드로 바꾸세요") \
  X(NO_DEVICES,          "No devices found", "기기를 찾지 못했습니다") \
  X(PAIRING_MODE_SCAN,   "Put your keyboard in pairing mode, then Scan", "키보드를 페어링 모드로 두고 검색하세요") \
  X(FORGET_THIS_KB,      "Forget this keyboard?", "이 키보드를 삭제할까요?") \
  X(NO_PAIRED,           "No paired keyboards", "등록된 키보드가 없습니다") \
  X(OPEN_BT_SETTINGS,    "Open Bluetooth in Settings to scan and connect.", "설정의 블루투스에서 검색해 연결하세요.") \
  X(TAG_ACTIVE,          "Active",          "사용 중") \
  X(TAG_REPAIR,          "Re-pair",         "다시 등록") \
  X(TAG_LAST_USED,       "Last used",       "최근") \
  /* keyboard layout editor */ \
  X(LAYED_ONE_KEY_FMT,   "%s  -  %d key changed by you", "%s  -  바꾼 키 %d개") \
  X(LAYED_KEYS_FMT,      "%s  -  %d keys changed by you", "%s  -  바꾼 키 %d개") \
  X(LAYED_PRESS_KEY,     "Press the key you want to change", "바꿀 키를 누르세요") \
  X(LAYED_KEY_FMT,       "Key %s",          "%s 키") \
  X(LAYED_KEY_CHANGED_FMT, "Key %s  (changed by you)", "%s 키  (바꿈)") \
  X(LAYED_NOTHING,       "nothing",         "없음") \
  X(LAYED_SPACE,         "space",           "공백") \
  X(LAYED_ACCENT_FMT,    "%s  accent",      "%s  악센트") \
  X(LAYED_TYPE_HINT_FMT, "Type what %s should type, then Save.", "%s: 글자 입력 후 저장하세요.") \
  X(LAYED_NOT_A_CHAR,    "That is not a character it can type", "입력할 수 없는 글자입니다") \
  X(LAYED_TYPES_NOTHING_FMT, "%s types nothing now", "%s: 이제 입력 없음") \
  X(LAYED_NOW_TYPES_FMT, "%s now types %s", "%s: 이제 %s 입력") \
  X(LAYED_NOW_TYPES_HIDDEN_FMT, "%s now types %s (the screen cannot show it)", "%s: 이제 %s 입력 (안 보임)") \
  X(LAYED_NOT_CHANGED_FMT, "%s is not changed, nothing to reset", "%s: 바뀐 것이 없습니다") \
  X(LAYED_RESET_TYPES_FMT, "%s is back to normal: types %s", "%s: 원래대로 (%s 입력)") \
  X(LAYED_RESET_FMT,     "%s is back to normal", "%s: 원래대로 돌아왔습니다") \
  /* wi-fi */ \
  X(ADD_WIFI,            "Add Wi-Fi",       "Wi-Fi 추가") \
  X(SCANNING_NETWORKS,   "Scanning for networks...", "네트워크 검색 중...") \
  X(NO_NETWORKS,         "No networks found", "네트워크를 찾지 못했습니다") \
  X(SCAN_FAILED,         "Scan failed",     "검색 실패") \
  X(SAVED_TAG,           "  (saved)",       "  (저장됨)") \
  X(LOCK,                "Lock",            "잠금") \
  X(PASSWORD_FOR_FMT,    "Password for %s", "%s 비밀번호") \
  X(TYPE_PASSWORD,       "Type the password on a Bluetooth keyboard.", "블루투스 키보드로 비밀번호를 입력하세요.") \
  X(CONNECTING_TO_FMT,   "Connecting to %s...", "%s 연결 중...") \
  X(NOT_SAVED,           "Not saved",       "저장 안 됨") \
  X(SAVE_PASSWORD,       "Save this password?", "이 비밀번호를 저장할까요?") \
  X(SAVED_PW_FAILED,     "Saved password failed", "저장된 비밀번호로 연결 실패") \
  X(FORGET_PASSWORD,     "Forget the saved password?", "저장된 비밀번호를 삭제할까요?") \
  X(WIFI_LIST_UNREADABLE, "The SD card's Wi-Fi list can't be read.", "SD 카드 Wi-Fi 목록을 읽을 수 없습니다.") \
  X(WIFI_LIST_FULL,      "8 networks are saved. Forget one in Settings.", "8개 저장됨. 설정에서 하나를 삭제하세요.") \
  X(WIFI_TOO_LONG,       "The name or password is too long.", "이름이나 비밀번호가 너무 깁니다.") \
  X(WIFI_SD_FAILED,      "The SD card did not take the change.", "SD 카드에 저장하지 못했습니다.") \
  /* cloud sync screen */ \
  X(SIGN_OUT_Q,          "Sign out?",       "로그아웃할까요?") \
  X(SIGN_OUT_OF_FMT,     "Sign out of %s on this device?", "%s에서 로그아웃할까요?") \
  X(SIGN_OUT_NOTES_1,    "Your notes stay on this device and in", "노트는 이 기기와 클라우드에 남습니다.") \
  X(SIGN_OUT_NOTES_2,    "the cloud. You can sign in again later.", "나중에 다시 로그인할 수 있습니다.") \
  X(SIGN_OUT_KEYS,       "Select signs out, Back cancels.", "선택: 로그아웃   뒤로: 취소") \
  X(CLOUD_STORAGE,       "Cloud storage",   "클라우드 저장소") \
  X(CONNECT_CLOUD_FMT,   "Connect %s",      "%s 연결") \
  X(CODE_APPROVED,       "Approved, connecting...", "승인됨, 연결 중...") \
  X(CODE_CHECKING,       "Checking...",     "확인 중...") \
  X(QR_STEP_1,           "1. Scan this with your phone camera", "1. 폰으로 스캔") \
  X(QR_STEP_2,           "2. Sign in and approve MicroSlate", "2. 로그인/승인") \
  X(QR_STEP_3_WAIT,      "3. Waiting for your approval...", "3. 승인 대기 중") \
  X(TIME_LEFT_FMT,       "Time left: %u:%02u", "남은 시간 %u:%02u") \
  X(QR_STEP_3_CODE_FMT,  "3. Type the code %s shows you:", "3. %s 코드 입력:") \
  X(CODE_TYPED_FMT,      "%d typed   -   %u:%02u left", "%d자   -   %u:%02u 남음") \
  X(CONTACTING_FMT,      "Contacting %s...", "%s 접속 중...") \
  X(DEVICE_STEP_1,       "1. On your phone or computer go to", "1. 휴대폰이나 컴퓨터에서 이 주소로:") \
  X(DEVICE_STEP_2,       "2. Enter this code:", "2. 이 코드를 입력:") \
  X(DEVICE_STEP_3,       "3. Sign in and approve MicroSlate", "3. 로그인하고 MicroSlate를 승인") \
  X(SYNCING,             "Syncing",         "동기화 중") \
  X(TRANSFERRING_FMT,    "Transferring %d of %d", "전송 중 %d/%d") \
  X(CHECKING_NOTES,      "Checking your notes...", "노트 확인 중...") \
  X(CHECKING_CLOUD_FMT,  "Checking %s...",  "%s 확인 중...") \
  X(NOT_CONNECTED_TO_FMT, "Not connected to %s.", "%s에 연결되지 않았습니다.") \
  X(CONNECT_TO_SYNC_1,   "Connect to keep your notes in sync with", "연결하면 휴대폰과 컴퓨터의") \
  X(CONNECT_TO_SYNC_2_FMT, "%s on your phone and computer.", "%s와 노트가 동기화됩니다.") \
  X(CONNECTED_AS_FMT,    "Connected as %s", "연결됨: %s") \
  X(LAST_SYNC_FAILED_FMT, "Last sync failed: %s", "동기화 실패: %s") \
  X(LAST_SYNC_FMT,       "Last sync %s",    "마지막 동기화 %s") \
  X(NEVER,               "never",           "없음") \
  X(AUTO_SYNC_EVERY_FMT, "Auto-sync: on, and every %u min while writing", "자동 동기화: 켬, 쓰는 중 %u분마다") \
  X(AUTO_SYNC_ON,        "Auto-sync: on (pause, close, browse)", "자동 동기화: 켬 (멈춤, 닫기, 목록)") \
  X(AUTO_SYNC_OFF,       "Auto-sync: off",  "자동 동기화: 끔") \
  X(AUTO_SYNC_PARTLY,    "Auto-sync: partly on", "자동 동기화: 일부 켬") \
  X(CLOUD_KEYS_SEVERAL,  "Keys: A auto-sync, C switch cloud, O sign out", "A: 자동 동기화  C: 클라우드  O: 로그아웃") \
  X(CLOUD_KEYS_ONE,      "Keys: A auto-sync, O sign out", "A: 자동 동기화  O: 로그아웃") \
  X(ERR_NO_CONNECTION,   "No connection",   "연결 없음") \
  X(ERR_SIGN_IN_EXPIRED, "Sign-in expired, reconnect", "로그인 만료, 다시 연결") \
  X(ERR_BUSY_FMT,        "%s is busy",      "%s 서버가 바쁩니다") \
  X(CLOUD_SYNCED_FMT,    "%s synced",       "%s 동기화됨") \
  X(CLOUD_NOT_SYNCED_FMT, "%s not synced",  "%s 동기화 안 됨") \
  X(NOT_SYNCED_FMT,      "Not synced: %s",  "동기화 안 됨: %s") \
  X(HOLD_UNREACHABLE_FMT, "Could not reach %s, opening the saved copy", "%s 연결 실패, 저장본을 엽니다") \
  X(HOLD_SLOW_FMT,       "%s is slow, opening the saved copy", "%s 응답 느림, 저장본을 엽니다") \
  X(SYNCING_WITH_FMT,    "Syncing with %s...", "%s와 동기화 중...") \
  X(NO_SAVED_WIFI,       "No saved Wi-Fi network", "저장된 Wi-Fi 없음") \
  X(DATE_NOT_SET,        "Date not set",    "날짜 미설정") \
  X(CANCELLED,           "Cancelled",       "취소됨") \
  /* sync engine messages */ \
  X(SYNC_NETWORK_BUSY,   "Network is busy", "네트워크가 바쁩니다") \
  X(SYNC_NOT_SIGNED_IN,  "Not signed in",   "로그인 안 됨") \
  X(SYNC_NO_CONNECTION_TO_FMT, "No connection to %s", "%s에 연결할 수 없습니다") \
  X(SYNC_BUSY_LATER_FMT, "%s is busy, try again later", "%s 서버 바쁨, 나중에 하세요") \
  X(SYNC_SAVE_SIGN_IN,   "Could not save sign-in", "로그인 정보를 저장하지 못했습니다") \
  X(SYNC_CLOUD_FULL,     "Cloud is full",   "클라우드가 가득 찼습니다") \
  X(SYNC_HTTP_FMT,       "%s (HTTP %d)",    "%s (HTTP %d)") \
  X(SYNC_SAVE_STATE,     "Could not save sync state", "동기화 상태를 저장하지 못했습니다") \
  X(SYNC_TOO_LONG,       "Took too long, try again", "시간이 지났습니다. 다시 하세요") \
  X(SYNC_RELAY_DOWN,     "Can't reach the sign-in service. Press Type code.", "Enter: 코드 입력") \
  X(SYNC_START_FAILED_FMT, "Could not start sign-in: %s", "로그인 시작 실패: %s") \
  X(SYNC_CODE_EXPIRED,   "The code expired, try again", "코드가 만료됐습니다. 다시 하세요") \
  X(SYNC_DECLINED,       "Sign-in was declined", "로그인이 거부됐습니다") \
  X(SYNC_SIGN_IN_FAILED_FMT, "Sign-in failed: %s", "로그인 실패: %s") \
  X(SYNC_NO_TOKEN,       "Sign-in gave no refresh token", "로그인 응답에 토큰이 없습니다") \
  X(SYNC_CODE_UNREACHABLE_FMT, "Could not reach %s. Try again.", "%s 연결 실패") \
  X(SYNC_CODE_REFUSED_FMT, "%s did not accept that. Type a code instead.", "%s 거부. 코드를 입력하세요") \
  X(SYNC_CODE_WRONG,     "That code did not work. Check it and try again.", "틀린 코드") \
  X(SYNC_SIGNED_IN,      "Signed in",       "로그인됨") \
  X(SYNC_SIGNED_IN_AS_FMT, "Signed in as %s", "로그인됨: %s") \
  X(SYNC_NO_ANSWER_FMT,  "No answer from %s", "%s 응답 없음") \
  X(SYNC_PREPARE_FOLDER, "Could not prepare the cloud folder", "클라우드 폴더를 준비하지 못했습니다") \
  X(SYNC_READ_FOLDER,    "Could not read the cloud folder", "클라우드 폴더를 읽지 못했습니다") \
  X(SYNC_BAD_LISTING,    "Unreadable folder listing", "폴더 목록을 읽을 수 없습니다") \
  X(SYNC_BAD_PAGING,     "Unexpected paging link", "알 수 없는 목록 링크") \
  X(SYNC_TOO_MANY_FILES, "Too many files in the cloud folder", "클라우드 폴더에 파일이 너무 많습니다") \
  X(SYNC_READ_NOTES,     "Could not read the notes folder", "노트 폴더를 읽지 못했습니다") \
  X(SYNC_MASS_DELETE,    "Many notes look deleted; nothing was removed", "지운 노트가 많아 보여 지우지 않았습니다") \
  X(SYNC_LOST_FMT,       "Lost the connection to %s", "%s 연결이 끊겼습니다") \
  X(SYNC_TRASH_FMT,      "Could not move %s to the trash", "%s: 휴지통으로 옮기지 못했습니다") \
  X(SYNC_REMOVE_FMT,     "Could not remove %s from the cloud (HTTP %d)", "%s: 클라우드에서 지우지 못했습니다 (HTTP %d)") \
  X(SYNC_DISAPPEARED_FMT, "%s disappeared during sync", "%s: 동기화 중에 사라졌습니다") \
  X(SYNC_UPLOAD_FMT,     "Could not upload %s (HTTP %d)", "%s: 올리지 못했습니다 (HTTP %d)") \
  X(SYNC_DOWNLOAD_FMT,   "Could not download %s (HTTP %d)", "%s: 받지 못했습니다 (HTTP %d)") \
  X(SYNC_VANISHED_FMT,   "%s vanished from the cloud during sync", "%s: 동기화 중에 클라우드에서 사라졌습니다") \
  X(SYNC_NOT_LISTED_FMT, "%s is not in the cloud listing", "%s: 클라우드 목록에 없습니다") \
  X(SYNC_INCOMPLETE_FMT, "Download of %s was incomplete", "%s: 받기가 끝나지 않았습니다") \
  X(SYNC_WRITE_FMT,      "Could not write %s", "%s: 쓰지 못했습니다") \
  X(SYNC_READ_FMT,       "Could not read %s", "%s: 읽지 못했습니다") \
  X(SYNC_BOTH_TOO_LARGE_FMT, "%s changed in both places and the cloud copy is too large for this device", "%s: 양쪽에서 바뀌었고 클라우드 사본이 너무 큽니다") \
  X(SUM_UPLOADED_FMT,    "%d uploaded",     "%d개 올림") \
  X(SUM_DOWNLOADED_FMT,  "%d downloaded",   "%d개 받음") \
  X(SUM_CONFLICT_FMT,    "%d conflict (kept both)", "충돌 %d개 (둘 다 보관)") \
  X(SUM_CONFLICTS_FMT,   "%d conflicts (kept both)", "충돌 %d개 (둘 다 보관)") \
  X(SUM_REMOVED_HERE_FMT, "%d removed here", "여기서 %d개 지움") \
  X(SUM_REMOVED_CLOUD_FMT, "%d removed from the cloud", "클라우드에서 %d개 지움") \
  X(SUM_WAITING_ONE_FMT, "%d waiting (note is open)", "%d개 대기 (노트 열림)") \
  X(SUM_WAITING_FMT,     "%d waiting (notes are open)", "%d개 대기 (노트 열림)") \
  X(SUM_TOO_LARGE_FMT,   "%d too large",    "%d개 너무 큼") \
  X(SUM_ERROR_FMT,       "%d error",        "오류 %d개") \
  X(SUM_ERRORS_FMT,      "%d errors",       "오류 %d개") \
  X(SUM_UP_TO_DATE,      "Everything is up to date", "모두 최신 상태입니다") \
  X(SUM_COPY_ENDS_FMT,   "\nThis device's copy ends in _%s", "\n이 기기의 사본은 _%s로 끝납니다") \
  X(SUM_COPIES_END_FMT,  "\nThis device's copies end in _%s", "\n이 기기의 사본은 _%s로 끝납니다") \
  /* transfer */ \
  X(ADD_A_PICTURE,       "Add a picture",   "그림 추가") \
  X(SEND_SLEEP_PICTURE,  "Send a sleep picture from your phone", "휴대폰에서 절전 그림 보내기") \
  X(SHARING_FMT,         "Sharing: %s",     "공유: %s") \
  X(RECEIVED_FMT,        "%d received",     "%d개 받음") \
  X(SENT_FMT,            "%d sent",         "%d개 보냄") \
  X(LOOKING_FOR_WIFI,    "Looking for Wi-Fi...", "Wi-Fi 찾는 중...") \
  X(NO_SAVED_WIFI_NEAR,  "No saved Wi-Fi network is in range.", "주변에 저장된 Wi-Fi가 없습니다.") \
  X(HOTSPOT_LINE_1,      "Start a hotspot: the MicroSlate makes its own Wi-Fi", "핫스팟을 켜면 MicroSlate가 직접") \
  X(HOTSPOT_LINE_2,      "for your phone or computer.", "휴대폰이나 컴퓨터용 Wi-Fi를 만듭니다.") \
  X(OR_ADD_NETWORK,      "Or add your network in Wi-Fi settings.", "또는 Wi-Fi 설정에서 추가하세요.") \
  X(START_HOTSPOT,       "Start hotspot",   "핫스팟") \
  X(WIFI_SETTINGS,       "Wi-Fi settings",  "Wi-Fi 설정") \
  X(OR_ADDRESS_FMT,      "or %s/%s",        "%s/%s") \
  X(PHONE_SCAN,          "Phone: scan the code", "휴대폰: 코드 스캔") \
  X(COMPUTER_OPEN,       "Computer: open",  "컴퓨터: 주소 열기") \
  X(USE_HOTSPOT,         "Use hotspot",     "핫스팟 사용") \
  X(NAME_FMT,            "Name: %s",        "%s") \
  X(PASSWORD_FMT,        "Password: %s",    "암호: %s") \
  X(JOIN_THIS_WIFI,      "1. Join this Wi-Fi", "1. 이 Wi-Fi에 연결") \
  X(OPEN_STEP,           "2. Open",         "2. 주소 열기") \
  X(ALL_NOTES,           "All notes",       "모든 노트") \
  X(SLEEP_PICTURE,       "Sleep picture",   "절전 그림") \
  X(HOTSPOT_FAILED,      "The hotspot did not start", "핫스팟이 켜지지 않았습니다") \
  X(WEB_NOT_SHARED,      "That note is not shared.", "공유하지 않은 노트입니다.") \
  X(WEB_NOTE_GONE,       "That note is not on the MicroSlate any more.", "그 노트는 이제 MicroSlate에 없습니다.") \
  X(WEB_TOO_MANY_CODES,  "MicroSlate: too many wrong codes. Wait half a minute, then try again.", "MicroSlate: 틀린 코드가 너무 많습니다. 30초 뒤에 다시 하세요.") \
  X(WEB_ADD_CODE,        "MicroSlate: add the code shown on the Transfer screen to the address, for example microslate.local/abcd", "MicroSlate: 전송 화면의 코드를 주소에 붙이세요. 예: microslate.local/abcd") \
  X(WEB_PICTURE_TOO_LARGE, "That picture is too large.", "그림이 너무 큽니다.") \
  X(WEB_PICTURE_NOT_STORED, "The MicroSlate could not store the picture.", "MicroSlate에 그림을 저장하지 못했습니다.") \
  X(WEB_PICTURE_SD,      "The MicroSlate could not store the picture (SD card).", "MicroSlate에 그림을 저장하지 못했습니다 (SD 카드).") \
  X(WEB_PICTURE_FOREIGN, "That is not a picture this page made. Reload the page and try again.", "이 페이지에서 만든 그림이 아닙니다. 페이지를 새로 고친 뒤 다시 하세요.") \
  X(WEB_PICTURES_FULL,   "The MicroSlate is full of pictures. Delete some on the device first.", "MicroSlate에 그림이 가득 찼습니다. 기기에서 먼저 몇 개를 지우세요.") \
  /* firmware update */ \
  X(NO_UPDATE,           "No update",       "업데이트 없음") \
  X(HAS_VERSION_FMT,     "MicroSlate version %s", "MicroSlate 버전 %s") \
  X(UPDATES_LATER,       "Updates for this device come with a later release.", "이 기기용 업데이트는 나중에 나옵니다.") \
  /* notices */ \
  X(NOTE_UNREADABLE,     "This note could not be read", "이 노트를 읽을 수 없습니다") \
  X(NOTE_UNREADABLE_SUB, "The SD card stopped before the end of the note.\nThe file has not been changed.\n\nPress any key to go back.", "노트를 읽는 중에 SD 카드가 멈췄습니다.\n파일은 바뀌지 않았습니다.\n\n아무 키나 누르면 돌아갑니다.") \
  X(NOTE_TOO_LARGE,      "This note is too large to open", "이 노트는 너무 커서 열 수 없습니다") \
  X(NOTE_SIZE_FMT,       "It is %u KB; this device holds up to %u KB.\n", "크기 %u KB, 최대 %u KB입니다.\n") \
  X(NOTE_JUST_OVER_FMT,  "It is just over %u KB, the most this device holds.\n", "최대 크기 %u KB를 조금 넘습니다.\n") \
  X(NOTE_TOO_LARGE_SUB,  "Split it into smaller notes on a computer.\nThe file has not been changed.\n\nPress any key to go back.", "컴퓨터에서 작은 노트로 나누세요.\n파일은 바뀌지 않았습니다.\n\n아무 키나 누르면 돌아갑니다.") \
  X(INSERT_SD_CARD,      "Insert it, then press any button.", "카드를 넣고 아무 버튼이나 누르세요.") \
  /* one radio at a time (X4): the keyboard is off while Wi-Fi is on */ \
  X(KB_OFF_WIFI,         "Keyboard off (Wi-Fi)", "키보드 꺼짐(Wi-Fi)") \
  X(KB_OFF_FOR_WIFI,     "The keyboard turns off for Wi-Fi", "Wi-Fi를 쓰는 동안 키보드가 꺼집니다") \
  X(KB_BACK_AFTER_WIFI,  "It reconnects when Wi-Fi is off.", "Wi-Fi를 끄면 다시 연결됩니다.") \
  X(WIFI_LOW_MEMORY,     "Wi-Fi: low memory", "Wi-Fi: 메모리 부족") \
  X(WIFI_KB_BUSY,        "Keyboard busy: retry", "키보드 연결 중") \
  X(WIFI_FAILED,         "Wi-Fi did not start", "Wi-Fi를 켜지 못했습니다") \
  X(WIFI_FAILED_RESTART, "Restarting to free its memory.", "메모리를 되찾으려고 다시 시작합니다.") \
  X(WAITING_KEYBOARD,    "Waiting for the keyboard...", "키보드 연결을 기다리는 중...") \
  /* X4 front-button hints: four cells along the buttons (ui_renderer.cpp, drawButtonHints) */ \
  X(BTN_SELECT,       "Select", "선택") \
  X(BTN_UP,           "Up", "위") \
  X(BTN_DOWN,         "Down", "아래") \
  X(BTN_PREV,         "Prev", "이전") \
  X(BTN_NEXT,         "Next", "다음") \
  X(BTN_PREV_TAB,     "Prev tab", "이전 탭") \
  X(BTN_NEXT_TAB,     "Next tab", "다음 탭") \
  X(BTN_OPEN,         "Open", "열기") \
  X(BTN_NEW_NOTE,     "New note", "새 노트") \
  X(BTN_TICK,         "Tick", "표시") \
  X(BTN_DELETE_N_FMT, "Del %d", "삭제 %d") \
  X(BTN_CHANGE,       "Change", "바꾸기") \
  X(BTN_PREFER,       "Prefer", "먼저 연결") \
  X(BTN_CONNECT,      "Connect", "연결") \
  X(BTN_USE,          "Use", "사용") \
  X(BTN_VIEW,         "View", "보기") \
  X(BTN_REMOVE,       "Remove", "지우기") \
  X(BTN_SAVE,         "Save", "저장") \
  X(BTN_FORMAT,       "Format", "형식") \
  X(BTN_CLOSE,        "Close", "닫기") \
  X(BTN_OK,           "OK", "확인") \
  X(BTN_YES,          "Yes", "예") \
  X(BTN_NO,           "No", "아니요") \
  X(BTN_CONTINUE,     "Continue", "계속") \
  X(BTN_OTHER_NETWORK, "Other", "다른 Wi-Fi") \
  X(BTN_TYPE_CODE,    "Type code", "코드 입력") \
  X(BTN_SYNC_NOW,     "Sync now", "동기화") \
  X(BTN_SIGN_OUT,     "Sign out", "로그아웃") \
  X(BTN_INSTALL,      "Install", "설치") \
  X(BTN_UPDATE,       "Update", "업데이트") \
  X(BTN_KEEP,         "Keep", "남기기") \
  X(BTN_HOTSPOT,      "Hotspot", "핫스팟") \
  X(BTN_WIFI,         "Wi-Fi", "Wi-Fi") \
  X(BTN_HOLD_GUIDE,   "Hold Select: pick notes to delete", "선택 길게 누르기: 삭제할 노트 고르기")

enum class StrId : uint16_t {
#define I18N_ENUM(id, en, ko) id,
  I18N_STRINGS(I18N_ENUM)
#undef I18N_ENUM
  COUNT
};

Language getLanguage();
void setLanguage(Language lang);
Language languageFromIndex(int index);   // out of range: ENGLISH
Language languageNext(Language lang);    // cycles
const char* languageName(Language lang); // in its own language: "English" / "한국어"

// The string for the current language: never nullptr, in flash.
const char* tr(StrId id);
const char* trIn(Language lang, StrId id);

// Drops an incomplete UTF-8 character that snprintf left at the end of `s`.
void utf8TrimTail(char* s);
