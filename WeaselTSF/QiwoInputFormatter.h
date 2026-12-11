#pragma once

#include <msctf.h>
#include <string>

class QiwoInputFormatter {
 public:
  static std::wstring GetTextBeforeRange(TfEditCookie ec, ITfRange* range);
  static std::wstring GetTextAfterRange(TfEditCookie ec, ITfRange* range);
  static std::wstring FormatCommitText(
      const std::wstring& commit_text,
      bool auto_commit_spacing,
      const std::wstring& before_cursor = std::wstring(),
      const std::wstring& after_cursor = std::wstring());
};
