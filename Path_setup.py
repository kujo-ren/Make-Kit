import argparse
import os
import platform
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def expand_directory(value: str) -> Path:
    directory = Path(value).expanduser().resolve()
    if not directory.is_dir():
        raise ValueError(f"指定されたパスは存在しないディレクトリです: {directory}")
    return directory


def add_to_windows_user_path(directory: Path) -> None:
    if os.name != "nt":
        raise RuntimeError("Windows以外の環境では実行できません。")

    import winreg

    value = str(directory)

    with winreg.OpenKey(
        winreg.HKEY_CURRENT_USER,
        "Environment",
        0,
        winreg.KEY_READ | winreg.KEY_SET_VALUE,
    ) as key:
        try:
            current, value_type = winreg.QueryValueEx(key, "Path")
        except FileNotFoundError:
            current, value_type = "", winreg.REG_EXPAND_SZ

        entries = [entry.strip() for entry in current.split(";") if entry.strip()]
        normalized = {os.path.normcase(os.path.normpath(entry)) for entry in entries}
        if os.path.normcase(os.path.normpath(value)) not in normalized:
            entries.append(value)

        winreg.SetValueEx(
            key,
            "Path",
            0,
            winreg.REG_EXPAND_SZ if value_type == winreg.REG_EXPAND_SZ else winreg.REG_SZ,
            ";".join(entries),
        )

    try:
        import ctypes

        ctypes.windll.user32.SendMessageTimeoutW(
            0xFFFF,
            0x001A,
            0,
            "Environment",
            0x0002,
            5000,
            None,
        )
    except (AttributeError, OSError):
        pass


def shell_setup_file() -> Path:
    system = platform.system()
    home = Path.home()
    if system == "Darwin":
        return home / ".zshrc"
    if system == "Linux":
        shell = Path(os.environ.get("SHELL", "")).name
        return home / (".zshrc" if shell == "zsh" else ".bashrc")
    raise RuntimeError(f"{system}は現在サポートされていません。")


def add_to_unix_shell_path(directory: Path) -> None:
    setup_file = shell_setup_file()
    setup_file.touch(exist_ok=True)

    export_line = f'export PATH="{directory}:$PATH"'
    content = setup_file.read_text(encoding="utf-8")
    if str(directory) not in content:
        with setup_file.open("a", encoding="utf-8") as file:
            if content and not content.endswith("\n"):
                file.write("\n")
            file.write(f"\n# Make-Kit\n{export_line}\n")


def install_directory() -> Path:
    if platform.system() == "Windows":
        local_app_data = Path(
            os.environ.get("LOCALAPPDATA") or Path.home() / "AppData" / "Local"
        )
        return local_app_data / "Make-Kit" / "bin"
    return Path.home() / ".local" / "bin"


def replace_makekit(source: Path | None, destination: Path, executable: str) -> None:
    staged = None
    backup = None
    try:
        if source is not None:
            descriptor, staged_name = tempfile.mkstemp(
                prefix=f"{destination.name}.",
                suffix=".tmp",
                dir=destination.parent,
            )
            os.close(descriptor)
            staged = Path(staged_name)
            shutil.copy2(source, staged)

        if destination.exists():
            descriptor, backup_name = tempfile.mkstemp(
                prefix=f"{destination.name}.backup-",
                dir=destination.parent,
            )
            os.close(descriptor)
            backup = Path(backup_name)
            backup.unlink()
            destination.replace(backup)

        if staged is not None:
            staged.replace(destination)
        else:
            installer = Path(__file__).resolve().with_name("mk_setup.py")
            if not installer.is_file():
                raise RuntimeError(f"インストーラーが見つかりません: {installer}")

            print(f"{executable} が見つからないため、mk_setup.pyでインストールします。")
            result = subprocess.run([sys.executable, str(installer)], cwd=destination.parent)
            if result.returncode != 0:
                raise RuntimeError(
                    f"mk_setup.pyが終了コード {result.returncode} で失敗しました。"
                )

        if not shutil.which(executable, path=str(destination.parent)):
            raise RuntimeError(f"インストール後も {executable} が見つかりません。")
        if backup is not None:
            backup.unlink()
    except (OSError, RuntimeError):
        if destination.exists():
            destination.unlink()
        if backup is not None and backup.exists():
            backup.replace(destination)
        raise
    finally:
        if staged is not None and staged.exists():
            staged.unlink()


def ensure_makekit(source_directory: Path, directory: Path, executable: str) -> None:
    directory.mkdir(parents=True, exist_ok=True)
    source = source_directory / executable
    destination = directory / executable

    if source.resolve() == destination.resolve() and shutil.which(
        executable, path=str(directory)
    ):
        return
    if source.is_file():
        replace_makekit(source, destination, executable)
    elif not shutil.which(executable, path=str(directory)):
        replace_makekit(None, destination, executable)


def install_kit_templates(source_directory: Path, directory: Path) -> None:
    project_roots = (source_directory, Path(__file__).resolve().parent)
    templates = {
        "c": ("c",),
        "cpp": ("cpp", "C++"),
        "python": ("python",),
        "csharp": ("csharp",),
        "rust": ("rust",),
    }

    for target_name, source_names in templates.items():
        candidates = [
            root / parent / name
            for root in project_roots
            for parent in ("kit", Path("src") / "kit")
            for name in source_names
        ]
        source = next((candidate for candidate in candidates if candidate.is_dir()), None)
        if source is None:
            print(
                f"警告: {target_name}用のkitテンプレートが見つかりません。",
                file=sys.stderr,
            )
            continue

        target = directory / "kit" / target_name
        if source.resolve() != target.resolve():
            shutil.copytree(source, target, dirs_exist_ok=True)


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Make-Kitをユーザー専用ディレクトリに配置してPATHに追加します。",
    )
    parser.add_argument(
        "directory",
        nargs="?",
        default=str(Path.cwd()),
        help="既存のmkを探すディレクトリ（省略時はカレントディレクトリ）",
    )
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    try:
        source_directory = expand_directory(args.directory)
    except ValueError as error:
        print(f"エラー: {error}", file=sys.stderr)
        return 1

    executable = "mk.exe" if platform.system() == "Windows" else "mk"
    directory = install_directory()

    try:
        ensure_makekit(source_directory, directory, executable)
        install_kit_templates(source_directory, directory)
        if platform.system() == "Windows":
            add_to_windows_user_path(directory)
            print(f"{directory} をユーザーPATHに追加しました。")
            print("PATHを反映するにはVS Codeを完全に終了して再起動してください。")
            print(f"今のPowerShellですぐ使う場合: $env:Path += \";{directory}\"")
        else:
            add_to_unix_shell_path(directory)
            setup_file = shell_setup_file()
            print(f"{directory} を {setup_file} のPATHに追加しました。")
            print(f"変更を反映するには source {setup_file} を実行してください。")
    except (RuntimeError, OSError) as error:
        print(f"エラー: Make-Kitを設定できませんでした: {error}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
