#include "stdafx.h"
#include "QiwoInputFormatter.h"

#include <qiwo_input_format.h>

#include <array>
#include <cstring>

namespace {

bool WideToUtf8(const std::wstring& value, std::string* output) {
  output->clear();
  if (value.empty()) {
    return true;
  }
  int length =
      WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.c_str(),
                          static_cast<int>(value.size()), nullptr, 0, nullptr,
                          nullptr);
  if (length <= 0) {
    return false;
  }
  output->resize(length);
  return WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.c_str(),
                             static_cast<int>(value.size()), output->data(),
                             length, nullptr, nullptr) == length;
}

bool Utf8ToWide(const char* value, std::wstring* output) {
  output->clear();
  if (!value || !*value) {
    return true;
  }
  int source_length = static_cast<int>(std::strlen(value));
  int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value,
                                   source_length, nullptr, 0);
  if (length <= 0) {
    return false;
  }
  output->resize(length);
  return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value,
                             source_length,
                             output->data(), length) == length;
}

std::wstring GetRangeText(TfEditCookie ec, ITfRange* range) {
  if (!range) {
    return {};
  }

  std::array<WCHAR, 9> buffer = {};
  ULONG fetched = 0;
  if (FAILED(range->GetText(ec, 0, buffer.data(),
                            static_cast<ULONG>(buffer.size() - 1),
                            &fetched))) {
    return {};
  }
  return std::wstring(buffer.data(), fetched);
}

}  // namespace

std::wstring QiwoInputFormatter::GetTextBeforeRange(TfEditCookie ec, ITfRange* range) {
  if (!range) {
    return {};
  }

  com_ptr<ITfRange> before;
  if (FAILED(range->Clone(&before))) {
    return {};
  }
  if (FAILED(before->Collapse(ec, TF_ANCHOR_START))) return {};
  LONG shifted = 0;
  if (FAILED(before->ShiftStart(ec, -8, &shifted, nullptr))) {
    return {};
  }
  auto text = GetRangeText(ec, before);
  if (!text.empty() && text.front() >= 0xdc00 && text.front() <= 0xdfff)
    text.erase(0, 1);
  return text;
}

std::wstring QiwoInputFormatter::GetTextAfterRange(TfEditCookie ec, ITfRange* range) {
  if (!range) {
    return {};
  }

  com_ptr<ITfRange> after;
  if (FAILED(range->Clone(&after))) {
    return {};
  }
  if (FAILED(after->Collapse(ec, TF_ANCHOR_END))) return {};
  LONG shifted = 0;
  if (FAILED(after->ShiftEnd(ec, 8, &shifted, nullptr))) {
    return {};
  }
  auto text = GetRangeText(ec, after);
  if (!text.empty() && text.back() >= 0xd800 && text.back() <= 0xdbff)
    text.pop_back();
  return text;
}

std::wstring QiwoInputFormatter::FormatCommitText(
    const std::wstring& commit_text,
    bool auto_commit_spacing,
    const std::wstring& before_cursor,
    const std::wstring& after_cursor) {
  if (commit_text.empty()) {
    return commit_text;
  }

  std::string commit_text_utf8;
  std::string before_cursor_utf8;
  std::string after_cursor_utf8;
  if (!WideToUtf8(commit_text, &commit_text_utf8) ||
      !WideToUtf8(before_cursor, &before_cursor_utf8) ||
      !WideToUtf8(after_cursor, &after_cursor_utf8)) {
    return commit_text;
  }

  QiwoInputFormatOptions options = {auto_commit_spacing};
  char* formatted = qiwo_input_format_commit_text(
      commit_text_utf8.c_str(),
      before_cursor.empty() ? nullptr : before_cursor_utf8.c_str(),
      after_cursor.empty() ? nullptr : after_cursor_utf8.c_str(), options);
  if (!formatted) {
    return commit_text;
  }

  std::wstring result;
  bool converted = Utf8ToWide(formatted, &result);
  qiwo_input_format_free_string(formatted);
  return converted ? result : commit_text;
}
