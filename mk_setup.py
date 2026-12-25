import platform
import stat
import sys
import urllib.request
from pathlib import Path

# 辞書でURLを
URLS = {
    "Windows": "https://github.com/kujo-ren/Make-Kit/releases/download/V0.0.1/mk.exe",
    "Linux": "https://github.com/kujo-ren/Make-Kit/releases/download/V0.0.1/mk",
}

system = platform.system()

# Windows or Linux以外は無理という
if system not in URLS:
    print(f"エラー: {system}は現在サポートされていません。")
    sys.exit(1)

filename = "mk.exe" if system == "Windows" else "mk"
dest = Path.cwd() / filename

print("Make-Kit V0.0.1")
print(f"{filename} をダウンロード中...")
urllib.request.urlretrieve(URLS[system], dest)

#Linux許可
if system == "Linux":
    dest.chmod(dest.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
print("セットアップが完了しました。")
if system == "Windows":
    print("./mk.exeで実行することができます。")
else:
    print("./mkで実行することができます。")
