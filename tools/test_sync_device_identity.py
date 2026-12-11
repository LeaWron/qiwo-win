"""Compile the Windows installation helper and check the shared ID contract.

The helper itself is portable; omit only its Windows precompiled-header include.
No installed input method or user data is accessed.
"""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


root = Path(__file__).resolve().parents[1]
cases = [json.loads(line) for line in (
    root / 'qiwo-sync-core/qiwo-sync/tests/fixtures/device_id_cases.jsonl'
).read_text(encoding='utf-8').splitlines()]
with tempfile.TemporaryDirectory(prefix='qiwo-sync-identity-') as tmp:
    work = Path(tmp)
    source = (root / 'WeaselDeployer/QiwoInstallationHelper.cpp').read_text(encoding='utf-8')
    (work / 'helper.cpp').write_text(source.replace('#include "stdafx.h"', ''), encoding='utf-8')
    (work / 'main.cpp').write_text('''
#include "QiwoInstallationHelper.h"
#include <iostream>
#include <iterator>
int main() {
  std::string device(std::istreambuf_iterator<char>(std::cin), {});
  const auto id = QiwoInstallationHelper::MakeSafeId(device);
  QiwoInstallationHelper::Ensure(std::filesystem::current_path(), device);
  std::cout << id;
}
''', encoding='utf-8')
    binary = work / 'identity.exe'
    if shutil.which('cl'):
        command = ['cl', '/nologo', '/EHsc', '/std:c++17', '/utf-8',
                   '/I' + str(root / 'WeaselDeployer'), 'main.cpp', 'helper.cpp', '/Fe' + str(binary)]
    else:
        command = ['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                   '-I', str(root / 'WeaselDeployer'), 'main.cpp', 'helper.cpp', '-o', str(binary)]
    subprocess.run(command, cwd=work, check=True)
    def ensure(user, device):
        return subprocess.check_output([str(binary)], cwd=user, input=device.encode()).decode()

    for i, case in enumerate(cases):
        user = work / str(i)
        user.mkdir()
        actual = ensure(user, case['input'])
        assert actual == case['expected'], (case, actual)
        assert f'installation_id: "{actual}"' in (user / 'installation.yaml').read_text()
        assert (user / 'sync' / actual).is_dir()
    # Existing exports must survive normalization of a configured Windows name.
    user = work / '中文用户名'
    old = user / 'sync' / 'DESKTOP-ABC123'
    old.mkdir(parents=True)
    snapshot = b'# Rime user dictionary\nlearned\tword\tc=1\n'
    (old / 'test.userdb.txt').write_bytes(snapshot)
    (user / 'installation.yaml').write_text('installation_id: "DESKTOP-ABC123"\nsync_dir: "sync"\n')
    assert ensure(user, 'DESKTOP-ABC123') == 'desktop-abc123'
    assert (user / 'sync/desktop-abc123/test.userdb.txt').read_bytes() == snapshot
    assert (user / 'sync').as_posix() in (user / 'installation.yaml').read_text(encoding='utf-8')
    outside = work / 'keep'
    outside.mkdir()
    (outside / 'marker').write_bytes(snapshot)
    for old_id in ('../../keep', r'..\..\keep', '.', ''):
        (user / 'installation.yaml').write_text(f'installation_id: "{old_id}"\n')
        assert ensure(user, 'safe') == 'safe'
        assert (outside / 'marker').read_bytes() == snapshot
        assert (user / 'sync/desktop-abc123/test.userdb.txt').read_bytes() == snapshot
print(f'PASS: {len(cases)} shared device IDs, installation/export identity, and snapshot migration')
