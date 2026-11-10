"""Real Windows service/Rime/IPC against disposable data and slow loopback DAV.

Run in CI or an explicitly named disposable local Windows account. The normal
desktop account must never be used for this test's temporary registry settings.
"""
import argparse
import getpass
import hashlib
import http.server
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import time
from urllib.parse import unquote
import winreg

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--platform', choices=('Win32', 'x64'), default='Win32')
parser.add_argument('--disposable-local-user', help='Dedicated temporary qiwo-sync-t* account only')
parser.add_argument('--artifacts-dir', type=Path, help='Preserve disposable fixture and DAV evidence')
args = parser.parse_args()
if args.disposable_local_user:
    account = getpass.getuser().lower()
    assert account == args.disposable_local_user.lower() and account.startswith('qiwo-sync-t'), (
        'Local tests require the explicitly named disposable qiwo-sync-t* account')
else:
    assert os.environ.get('GITHUB_ACTIONS') == 'true', 'Use CI or --disposable-local-user in a dedicated account'
output = Path('output').resolve()
server = next(output / n for n in ('QiwoServer.exe', 'WeaselServer.exe') if (output / n).exists())
deployer = next(output / n for n in ('QiwoDeployer.exe', 'WeaselDeployer.exe') if (output / n).exists())
tester = Path(f'msbuild/Release/{args.platform}/TestWeaselIPC.exe').resolve()
assert tester.exists()
shutil.copy2(tester, output / tester.name)
tester = output / tester.name
remote = {
    'sync/other-device/qiwo_sync_test.userdb.txt': (
        '# Rime user dictionary\n#@/db_name\tqiwo_sync_test\n#@/db_type\tuserdb\n'
        '#@/rime_version\t1.16.1\n#@/tick\t100\n#@/user_id\tother-device\n'
        'xin ci \t新词\tc=100 d=100 t=100\n').encode(),
    'qiwo_sync_test.custom.yaml': b'patch:\n  menu/page_size: 6\n',
}
remote['.qiwo-sync-manifest.json'] = json.dumps({
    'version': 1, 'deviceId': 'other-device', 'frontend': 'qiwo-android',
    'updatedAtUtc': '2026-10-10T00:00:00Z', 'files': {
        path: {'relativePath': path, 'size': len(data), 'sha256': hashlib.sha256(data).hexdigest(),
               'lastWriteUtc': '2026-10-10T00:00:00Z'} for path, data in remote.items()
    }}).encode()

class Dav(http.server.BaseHTTPRequestHandler):
    def log_message(self, *_): pass
    def handle_request(self):
        time.sleep(1.5) # prove service responsiveness while the network is slow
        path = unquote(self.path).removeprefix('/dav/').removeprefix('/dav')
        if self.command == 'PROPFIND': code, data = 207, b''
        elif self.command == 'MKCOL': code, data = 201, b''
        elif self.command == 'PUT':
            remote[path] = self.rfile.read(int(self.headers.get('Content-Length', '0')))
            code, data = 201, b''
        else:
            data = remote.get(path)
            code, data = (404, b'') if data is None else (200, data)
        self.send_response(code); self.send_header('Content-Length', str(len(data))); self.end_headers()
        try: self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError): pass
    do_GET = do_PUT = do_PROPFIND = do_MKCOL = handle_request

http = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Dav)
threading.Thread(target=http.serve_forever, daemon=True).start()

# Existing registry values are restored even in the ephemeral runner.
key = winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\Qiwo')
try: original = winreg.QueryValueEx(key, 'RimeUserDir')
except FileNotFoundError: original = None
with tempfile.TemporaryDirectory(prefix='qiwo-native-safe-sync-') as tmp:
    user = Path(tmp).resolve(); winreg.SetValueEx(key, 'RimeUserDir', 0, winreg.REG_SZ, str(user))
    data = output / 'data'; data.mkdir(exist_ok=True)
    (data / 'default.yaml').write_text('config_version: "1"\nschema_list:\n  - schema: qiwo_sync_test\n', encoding='utf-8')
    (data / 'weasel.yaml').write_text('config_version: "1"\nstyle:\n  inline_preedit: true\n', encoding='utf-8')
    (data / 'qiwo_sync_test.schema.yaml').write_text('''schema:
  schema_id: qiwo_sync_test
  name: Safe Sync Fixture
  version: "1"
switches:
  - name: ascii_mode
    reset: 0
engine:
  processors: [ascii_composer, speller, selector, navigator, express_editor]
  segmentors: [ascii_segmentor, abc_segmentor, fallback_segmentor]
  translators: [script_translator]
speller:
  alphabet: abcdefghijklmnopqrstuvwxyz
translator:
  dictionary: qiwo_sync_test
menu:
  page_size: 5
''', encoding='utf-8')
    (data / 'qiwo_sync_test.dict.yaml').write_text('''---
name: qiwo_sync_test
version: "1"
sort: by_weight
...
原始词\tyuan shi ci\t100
新\txin\t100
词\tci\t100
''', encoding='utf-8')
    (user / 'installation.yaml').write_text('installation_id: "win-ci"\nsync_dir: "sync"\n', encoding='utf-8')
    (user / '.qiwo-sync').mkdir()
    # Windows hostnames commonly contain capitals. Native export normalizes the
    # directory to win-ci; the uploader must use that same identity.
    (user / '.qiwo-sync/webdav.ini').write_text('[webdav]\ndevice_id=WIN-CI\nauto_sync=0\n', encoding='utf-8')
    (user / 'custom_phrase.txt').write_text('手动短语\tmanual\t1\n', encoding='utf-8')
    (user / 'weasel.custom.yaml').write_text('patch:\n  style/font_point: 14\n', encoding='utf-8')
    env = dict(os.environ, QIWO_WEBDAV_URL=f'http://127.0.0.1:{http.server_port}/dav')
    process = None
    try:
        subprocess.run([str(deployer), '/deploy'], env=env, check=True, timeout=120)
        process = subprocess.Popen([str(server)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            result = subprocess.run([str(deployer), '/sync-apply-capability'], capture_output=True, timeout=10)
            if result.returncode == 0: break
            time.sleep(.3)
        else: raise AssertionError('Native service never became ready')
        assert result.stdout.strip() == b'qiwo-sync-apply-v1'
        subprocess.run([str(tester), '/safe-sync-smoke', str(user), str(deployer)], env=env, check=True, timeout=240)
        own_snapshot = 'sync/win-ci/qiwo_sync_test.userdb.txt'
        assert own_snapshot in remote, 'Manual sync did not upload its own learning snapshot'
        assert '原始词' in remote[own_snapshot].decode('utf-8'), 'Uploaded snapshot lacks actual learning'
        assert remote['custom_phrase.txt'] == (user / 'custom_phrase.txt').read_bytes()
        assert remote['weasel.custom.yaml'] == (user / 'weasel.custom.yaml').read_bytes()
        manifest = json.loads(remote['.qiwo-sync-manifest.json'])
        assert own_snapshot in manifest['files'], 'Own snapshot missing from published manifest'
        cli = output / 'qiwo-sync/qiwo-rime-sync.exe'
        state = json.loads(subprocess.check_output([str(cli), 'sync-state', '--rime-user-dir', str(user)]))
        assert not state['pendingMerge'], state
        assert len(state['pendingDeploy']) == 1, state
        assert state['pendingDeploy'][0]['path'] == 'qiwo_sync_test.custom.yaml'
        assert 'page_size: 5' in (user / 'build/qiwo_sync_test.schema.yaml').read_text(encoding='utf-8')
        assert '新词' in (user / 'sync/win-ci/qiwo_sync_test.userdb.txt').read_text(encoding='utf-8')
        before_restart = (user / 'build/qiwo_sync_test.schema.yaml').stat().st_mtime_ns
        process.terminate(); process.wait(timeout=10)
        process = subprocess.Popen([str(server)], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            if subprocess.run([str(deployer), '/sync-apply-capability'], capture_output=True, timeout=10).returncode == 0: break
            time.sleep(.3)
        else: raise AssertionError('Native service did not restart')
        assert (user / 'build/qiwo_sync_test.schema.yaml').stat().st_mtime_ns == before_restart
        state = json.loads(subprocess.check_output([str(cli), 'sync-state', '--rime-user-dir', str(user)]))
        assert len(state['pendingDeploy']) == 1, 'Restart must preserve pending deployment'

        # Exercise the real timer rather than calling /sync ourselves: all three
        # personal-data categories must transfer without compiling configuration.
        remote['qiwo_sync_test.custom.yaml'] = b'patch:\n  menu/page_size: 7\n'
        manifest = json.loads(remote['.qiwo-sync-manifest.json'])
        entry = manifest['files']['qiwo_sync_test.custom.yaml']
        entry['size'] = len(remote['qiwo_sync_test.custom.yaml'])
        entry['sha256'] = hashlib.sha256(remote['qiwo_sync_test.custom.yaml']).hexdigest()
        remote['.qiwo-sync-manifest.json'] = json.dumps(manifest).encode()
        phrase = '自动短语\tautomatic\t1\n'.encode('utf-8')
        (user / 'custom_phrase.txt').write_bytes(phrase)
        custom = b'patch:\n  style/font_point: 15\n'
        (user / 'weasel.custom.yaml').write_bytes(custom)
        (user / '.qiwo-sync/webdav.ini').write_text(
            '[webdav]\ndevice_id=WIN-CI\nauto_sync=1\nsync_interval_minutes=1\n', encoding='utf-8')
        deadline = time.monotonic() + 180
        while time.monotonic() < deadline:
            try:
                task = json.loads((user / '.qiwo-sync/native-task.json').read_text(encoding='utf-8'))
                ready = (task['phase'] == 'succeeded'
                         and remote.get('custom_phrase.txt') == phrase
                         and remote.get('weasel.custom.yaml') == custom
                         and (user / 'qiwo_sync_test.custom.yaml').read_bytes() == remote['qiwo_sync_test.custom.yaml'])
                if ready: break
            except (FileNotFoundError, json.JSONDecodeError):
                pass
            time.sleep(.3)
        else: raise AssertionError('Automatic sync did not transfer custom settings and phrases')
        (user / '.qiwo-sync/webdav.ini').write_text('[webdav]\ndevice_id=WIN-CI\nauto_sync=0\n', encoding='utf-8')
        assert own_snapshot in remote, 'Automatic sync lost the native learning snapshot'
        assert (user / 'build/qiwo_sync_test.schema.yaml').stat().st_mtime_ns == before_restart
        state = json.loads(subprocess.check_output([str(cli), 'sync-state', '--rime-user-dir', str(user)]))
        assert state['pendingDeploy'], 'Automatic sync unexpectedly acknowledged deployment'
        print('PASS: manual snapshot upload with uppercase ID; automatic personal-data sync without deployment')
        subprocess.run([str(deployer), '/deploy'], env=env, check=True, timeout=120)
        state = json.loads(subprocess.check_output([str(cli), 'sync-state', '--rime-user-dir', str(user)]))
        assert not state['pendingDeploy'], state
        assert 'page_size: 7' in (user / 'build/qiwo_sync_test.schema.yaml').read_text(encoding='utf-8')
        print('PASS: configuration stays pending; manual deployment applies and acknowledges only its batch')
    finally:
        if process:
            process.terminate()
            try: process.wait(timeout=10)
            except subprocess.TimeoutExpired: process.kill(); process.wait()
        if original: winreg.SetValueEx(key, 'RimeUserDir', 0, original[1], original[0])
        else:
            try: winreg.DeleteValue(key, 'RimeUserDir')
            except FileNotFoundError: pass
        http.shutdown()
        if args.artifacts_dir:
            artifacts = args.artifacts_dir.resolve()
            artifacts.mkdir(parents=True, exist_ok=True)
            shutil.copytree(user, artifacts / 'rime-user-dir', dirs_exist_ok=True)
            logs = Path(tempfile.gettempdir()) / 'rime.weasel'
            if logs.is_dir(): shutil.copytree(logs, artifacts / 'native-logs', dirs_exist_ok=True)
            for relative, data in remote.items():
                target = artifacts / 'webdav' / relative
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(data)
winreg.CloseKey(key)
