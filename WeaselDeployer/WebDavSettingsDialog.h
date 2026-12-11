#pragma once

#include "QiwoWebDavSettings.h"
#include "resource.h"

class WebDavSettingsDialog : public CDialogImpl<WebDavSettingsDialog> {
 public:
  enum { IDD = IDD_WEBDAV_SETTINGS };

 protected:
  static constexpr UINT kTestComplete = WM_APP + 1;
  BEGIN_MSG_MAP(WebDavSettingsDialog)
  MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
  MESSAGE_HANDLER(kTestComplete, OnTestComplete)
  MESSAGE_HANDLER(WM_CLOSE, OnClose)
  COMMAND_ID_HANDLER(IDOK, OnSave)
  COMMAND_ID_HANDLER(IDCANCEL, OnCancel)
  COMMAND_ID_HANDLER(IDC_WEBDAV_TEST_CONNECTION, OnTestConnection)
  END_MSG_MAP()

  LRESULT OnInitDialog(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnTestComplete(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnClose(UINT, WPARAM, LPARAM, BOOL&);
  LRESULT OnSave(WORD, WORD, HWND, BOOL&);
  LRESULT OnCancel(WORD, WORD, HWND, BOOL&);
  LRESULT OnTestConnection(WORD, WORD, HWND, BOOL&);

 private:
  std::wstring GetText(int control_id) const;
  void SetText(int control_id, const std::wstring& value);

  UINT_PTR test_id_ = 0;
  QiwoWebDavSettings settings_;
};
