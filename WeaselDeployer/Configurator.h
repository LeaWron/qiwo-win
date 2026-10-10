#pragma once
#include <string>

class UIStyleSettings;

class Configurator {
 public:
  explicit Configurator();

  void Initialize();
  int Run(bool installing);
  int UpdateWorkspace(bool report_errors = false);
  int DictManagement();
  int SyncUserData();
  int SyncUserDict();
  int MergePending();
  int SyncSettings();
  int CleanupResiduals(const std::wstring& id);
  static int CleanupCapability();
  static int SyncApplyCapability();

 private:
  int InitFrost();
  int SyncWebDav(bool user_dict_only, bool merge_only = false);
};
