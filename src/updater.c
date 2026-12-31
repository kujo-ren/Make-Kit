#include "makekit.h"
#include <stdio.h>

#ifdef _WIN32
#include <windows.h>

#define UPDATE_URL "https://github.com/kujo-ren/Make-Kit/releases/latest/download/mk.exe"

static int quote_powershell(const char *source, char *target, size_t capacity) {
    size_t in = 0;
    size_t out = 0;

    while (source[in] != '\0') {
        if (source[in] == '\'') {
            if (out + 2 >= capacity) {
                return -1;
            }
            target[out++] = '\'';
            target[out++] = '\'';
        } else {
            if (out + 1 >= capacity) {
                return -1;
            }
            target[out++] = source[in];
        }
        in++;
    }
    target[out] = '\0';
    return 0;
}

static int create_temp_file(const char *directory, const char *prefix, char *path) {
    if (GetTempFileNameA(directory, prefix, 0, path) == 0) {
        fprintf(stderr, "error: failed to create a temporary file (Windows error %lu)\n",
                (unsigned long)GetLastError());
        return -1;
    }
    return 0;
}

static int write_download_script(const char *script_path, const char *download_path) {
    char quoted_path[MAX_PATH * 2];
    FILE *file;
    int failed;

    if (quote_powershell(download_path, quoted_path, sizeof(quoted_path)) != 0) {
        fprintf(stderr, "error: update path is too long\n");
        return -1;
    }
    file = fopen(script_path, "wb");
    if (file == NULL) {
        perror(script_path);
        return -1;
    }

    fputs("\xEF\xBB\xBF$ErrorActionPreference = 'Stop'\n"
          "$ProgressPreference = 'SilentlyContinue'\n"
          "[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12\n"
          "try {\n"
          "    Invoke-WebRequest -Uri '" UPDATE_URL "' -OutFile '", file);
    fputs(quoted_path, file);
    fputs("' -UseBasicParsing -TimeoutSec 120\n"
          "} catch {\n"
          "    Write-Error $_\n"
          "    exit 1\n"
          "}\n", file);
    failed = ferror(file);
    if (fclose(file) != 0) {
        failed = 1;
    }
    if (failed) {
        fprintf(stderr, "error: failed to write the update download script\n");
        return -1;
    }
    return 0;
}

static int write_install_script(
    const char *script_path,
    const char *exe_path,
    const char *download_path,
    DWORD process_id
) {
    char quoted_exe[MAX_PATH * 2];
    char quoted_download[MAX_PATH * 2];
    FILE *file;
    int failed;

    if (quote_powershell(exe_path, quoted_exe, sizeof(quoted_exe)) != 0 ||
        quote_powershell(download_path, quoted_download, sizeof(quoted_download)) != 0) {
        fprintf(stderr, "error: update path is too long\n");
        return -1;
    }
    file = fopen(script_path, "wb");
    if (file == NULL) {
        perror(script_path);
        return -1;
    }

    fprintf(file,
        "\xEF\xBB\xBF$ErrorActionPreference = 'Stop'\n"
        "$target = '%s'\n"
        "$download = '%s'\n"
        "$parentId = %lu\n"
        "$backup = $target + '.backup-' + [guid]::NewGuid().ToString('N')\n"
        "$updated = $false\n"
        "$failure = ''\n"
        "try {\n"
        "    while (Get-Process -Id $parentId -ErrorAction SilentlyContinue) { "
        "Start-Sleep -Milliseconds 200 }\n"
        "    Move-Item -LiteralPath $target -Destination $backup\n"
        "    try {\n"
        "        Move-Item -LiteralPath $download -Destination $target\n"
        "        Remove-Item -LiteralPath $backup -Force\n"
        "        $updated = $true\n"
        "    } catch {\n"
        "        if (Test-Path -LiteralPath $target) { "
        "Remove-Item -LiteralPath $target -Force }\n"
        "        if (Test-Path -LiteralPath $backup) { "
        "Move-Item -LiteralPath $backup -Destination $target }\n"
        "        throw\n"
        "    }\n"
        "} catch {\n"
        "    $failure = $_.Exception.Message\n"
        "} finally {\n"
        "    if (Test-Path -LiteralPath $download) { "
        "Remove-Item -LiteralPath $download -Force }\n"
        "    if (Test-Path -LiteralPath $PSCommandPath) { "
        "Remove-Item -LiteralPath $PSCommandPath -Force }\n"
        "}\n"
        "$shell = New-Object -ComObject WScript.Shell\n"
        "if ($updated) {\n"
        "    [void]$shell.Popup('Make-Kitのアップデートが完了しました。', 0, "
        "'Make-Kit', 64)\n"
        "} else {\n"
        "    [void]$shell.Popup(('アップデートに失敗しました: ' + $failure), 0, "
        "'Make-Kit', 16)\n"
        "}\n",
        quoted_exe,
        quoted_download,
        (unsigned long)process_id
    );
    failed = ferror(file);
    if (fclose(file) != 0) {
        failed = 1;
    }
    if (failed) {
        fprintf(stderr, "error: failed to write the update install script\n");
        return -1;
    }
    return 0;
}

static int run_powershell_script(const char *script_path, int wait_for_exit) {
    char command[MAX_PATH * 2 + 128];
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    DWORD exit_code = 0;
    int written;

    written = snprintf(
        command,
        sizeof(command),
        "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"%s\"",
        script_path
    );
    if (written < 0 || (size_t)written >= sizeof(command)) {
        fprintf(stderr, "error: PowerShell command is too long\n");
        return -1;
    }

    ZeroMemory(&startup, sizeof(startup));
    ZeroMemory(&process, sizeof(process));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(
            NULL,
            command,
            NULL,
            NULL,
            FALSE,
            CREATE_NO_WINDOW,
            NULL,
            NULL,
            &startup,
            &process)) {
        fprintf(stderr, "error: failed to start PowerShell (Windows error %lu)\n",
                (unsigned long)GetLastError());
        return -1;
    }

    if (!wait_for_exit) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return 0;
    }

    if (WaitForSingleObject(process.hProcess, INFINITE) != WAIT_OBJECT_0 ||
        !GetExitCodeProcess(process.hProcess, &exit_code)) {
        fprintf(stderr, "error: failed while waiting for the download process\n");
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return -1;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return exit_code == 0 ? 0 : -1;
}

static int is_windows_executable(const char *path) {
    unsigned char header[2];
    FILE *file = fopen(path, "rb");
    long length;

    if (file == NULL) {
        perror(path);
        return 0;
    }
    if (fseek(file, 0, SEEK_END) != 0 || (length = ftell(file)) < 1024 ||
        fseek(file, 0, SEEK_SET) != 0 || fread(header, 1, sizeof(header), file) != sizeof(header)) {
        fclose(file);
        return 0;
    }
    fclose(file);
    return header[0] == 'M' && header[1] == 'Z';
}

int update_makekit(void) {
    char exe_path[MAX_PATH] = {0};
    char exe_directory[MAX_PATH] = {0};
    char download_path[MAX_PATH] = {0};
    char download_script[MAX_PATH] = {0};
    char install_script[MAX_PATH] = {0};
    char *last_separator;
    DWORD path_length;

    path_length = GetModuleFileNameA(NULL, exe_path, sizeof(exe_path));
    if (path_length == 0 || path_length >= sizeof(exe_path)) {
        fprintf(stderr, "error: failed to locate the running executable\n");
        return 1;
    }
    snprintf(exe_directory, sizeof(exe_directory), "%s", exe_path);
    last_separator = strrchr(exe_directory, '\\');
    if (last_separator == NULL) {
        last_separator = strrchr(exe_directory, '/');
    }
    if (last_separator == NULL) {
        fprintf(stderr, "error: failed to locate the executable directory\n");
        return 1;
    }
    *last_separator = '\0';
    if (exe_directory[1] == ':' && exe_directory[2] == '\0') {
        exe_directory[2] = '\\';
        exe_directory[3] = '\0';
    }

    if (create_temp_file(exe_directory, "mku", download_path) != 0 ||
        create_temp_file(exe_directory, "mku", download_script) != 0 ||
        create_temp_file(exe_directory, "mku", install_script) != 0) {
        DeleteFileA(download_path);
        DeleteFileA(download_script);
        DeleteFileA(install_script);
        return 1;
    }
    DeleteFileA(download_path);

    if (write_download_script(download_script, download_path) != 0) {
        DeleteFileA(download_path);
        DeleteFileA(download_script);
        DeleteFileA(install_script);
        return 1;
    }

    printf("[mk] downloading the latest Windows release...\n");
    fflush(stdout);
    if (run_powershell_script(download_script, 1) != 0) {
        fprintf(stderr, "error: download failed; check the network and GitHub release asset\n");
        DeleteFileA(download_path);
        DeleteFileA(download_script);
        DeleteFileA(install_script);
        return 1;
    }
    DeleteFileA(download_script);

    if (!is_windows_executable(download_path)) {
        fprintf(stderr, "error: downloaded release is not a valid Windows executable\n");
        DeleteFileA(download_path);
        DeleteFileA(install_script);
        return 1;
    }

    if (write_install_script(
            install_script,
            exe_path,
            download_path,
            GetCurrentProcessId()) != 0) {
        DeleteFileA(download_path);
        DeleteFileA(install_script);
        return 1;
    }

    if (run_powershell_script(install_script, 0) != 0) {
        fprintf(stderr, "error: failed to start the update installer\n");
        DeleteFileA(download_path);
        DeleteFileA(install_script);
        return 1;
    }

    printf("[mk] update downloaded; replacing the executable after this process exits\n");
    return 0;
}

#else

int update_makekit(void) {
    fprintf(stderr, "error: automatic updates are currently supported on Windows only\n");
    return 1;
}

#endif
