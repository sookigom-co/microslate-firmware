#!/bin/sh
# Build and run the editor host tests on hinton-server (no device, no PlatformIO): layout, undo history, the editor and note line endings.
# Usage (from the repo root):  sh test/editor/run-on-hinton.sh
set -e
tar czf - src/config.h src/editor_layout.h src/editor_layout.cpp src/edit_history.h src/edit_history.cpp src/hangul_ime.h \
  src/hangul_ime.cpp src/text_editor.h src/text_editor.cpp src/editor_prof.h src/note_format.h src/note_format.cpp \
  src/sync/cloud_service.h test/editor | ssh hinton-server 'rm -rf /tmp/mseditor && mkdir -p /tmp/mseditor && cd /tmp/mseditor && tar xzmf - &&
  F="-std=c++17 -O1 -Wall -Wextra -g -fsanitize=address,undefined" &&
  g++ $F -I src test/editor/test_layout.cpp src/editor_layout.cpp -o /tmp/mseditor/t &&
  /tmp/mseditor/t &&
  g++ $F -I src test/editor/test_history.cpp src/edit_history.cpp src/hangul_ime.cpp -o /tmp/mseditor/h &&
  /tmp/mseditor/h &&
  g++ $F -I test/editor/stubs -I src test/editor/test_text_editor.cpp src/editor_layout.cpp src/edit_history.cpp \
    src/hangul_ime.cpp -o /tmp/mseditor/e &&
  /tmp/mseditor/e &&
  g++ $F -I src test/editor/test_note_format.cpp src/note_format.cpp -o /tmp/mseditor/f &&
  /tmp/mseditor/f'
