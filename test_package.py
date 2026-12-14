"""Run against a built plugin.exe with Qt Core on PATH."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

exe = Path(sys.argv[1]).resolve()


def call(method, **params):
    data = json.dumps(dict(jsonrpc="2.0", id=1, method=method, params=params))
    p = subprocess.run([exe], input=(data+"\n").encode(), capture_output=True, check=True, timeout=5)
    reply = json.loads(p.stdout)
    assert reply["jsonrpc"] == "2.0" and reply["id"] == 1
    return reply["result"]


assert call("initialize") == {"platform":"local", "apiVersion":1}
assert call("inspect", path=Path(sys.executable).as_uri())["executable_path"] == Path(sys.executable).as_posix()
for bad in ("steam://install/206440", "steam://rungameid/0", "steam://rungameid/12?a", "https://example.org", "missing.exe"):
    assert "error" in call("inspect", path=bad)
with tempfile.TemporaryDirectory(prefix="Local Test ") as folder:
    root = Path(folder)
    url = root / "test.url"
    url.write_text("[InternetShortcut]\nURL=steam://rungameid/206440\n")
    assert call("inspect", path=str(url))["executable_path"] == "steam://rungameid/206440"
    assert "error" in call("launch", path=str(url), arguments="unexpected")
    url.write_text("[InternetShortcut]\nURL=https://example.org\n")
    assert "error" in call("inspect", path=str(url))
    (root/"probe.py").write_text("import sys,pathlib\npathlib.Path('ok.txt').write_text(sys.argv[1])\n")
    subprocess.run(["powershell.exe","-NoProfile","-NonInteractive","-Command",
                    "$link=(New-Object -ComObject WScript.Shell).CreateShortcut($env:TEST_LINK);"
                    "$link.TargetPath=$env:TEST_EXE; $link.WorkingDirectory=$env:TEST_FOLDER;"
                    "$link.Arguments='probe.py \"argument with spaces\"'; $link.Save()"],
                   env=dict(os.environ,TEST_LINK=str(root/"test.lnk"),
                            TEST_EXE=sys.executable,TEST_FOLDER=folder), check=True)
    target = call("inspect", path=str(root/"test.lnk"))
    assert Path(target["executable_path"]) == Path(sys.executable)
    assert Path(target["working_directory"]) == root
    assert call("launch", path=target["executable_path"], arguments=target["arguments"],
                working_directory=target["working_directory"])["launched"]
    for _ in range(100):
        if (root/"ok.txt").exists() and (root/"ok.txt").stat().st_size:
            break
        time.sleep(.05)
    assert (root/"ok.txt").read_text()=="argument with spaces"
print("PASS EXE, file URI, shortcut, arguments, working directory, Steam URL and invalid inputs")
