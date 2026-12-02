/*macOS uninstaller
this cpp uninstall macOS on VMware
folder backup save VMware files


MIT License

Copyright (c) 2026 vlad-projects

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.*/

#include <iostream>
#include <vector>
#include <string>
#include <filesystem>
#include <windows.h>
#include <tlhelp32.h>

namespace fs = std::filesystem;

const std::string VERSION = "4.2.8";
const std::string PROJECT_NAME = "macOS Unlocker Uninstaller";
const std::string COPYRIGHT = "© 2026 vlad-projects";

struct VMwareInfo {
    fs::path baseAppDir;
    fs::path backDir;
    fs::path pathVMwareBase;
    fs::path pathVMXDefault;
    fs::path pathVMXDebug;
    
    std::wstring workstation = L"vmware.exe";
    std::wstring player      = L"vmplayer.exe";
    std::wstring vmxDefault  = L"vmware-vmx.exe";
    std::wstring tray        = L"vmware-tray.exe";
    std::wstring shellExt    = L"vmware-shell-ext-thunker.exe";

    std::wstring authD = L"VMAuthdService";
    std::wstring hostD = L"VMwareHostd";
    std::wstring usbD  = L"VMUSBArbService";
};

fs::path GetCurrentExecutableDirectory() {
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(NULL, buffer, MAX_PATH);
    fs::path exePath(buffer);
    return exePath.parent_path();
}

std::wstring GetVMwareInstallPath() {
    HKEY hKey;
    wchar_t buffer[MAX_PATH];
    DWORD bufferSize = sizeof(buffer);
    
    LPCWSTR regPaths[] = {
        L"SOFTWARE\\WOW6432Node\\VMware, Inc.\\VMware Workstation",
        L"SOFTWARE\\VMware, Inc.\\VMware Workstation",
        L"SOFTWARE\\WOW6432Node\\VMware, Inc.\\VMware Player",
        L"SOFTWARE\\VMware, Inc.\\VMware Player"
    };

    for (const auto& path : regPaths) {
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
            if (RegQueryValueExW(hKey, L"InstallPath", NULL, NULL, (LPBYTE)buffer, &bufferSize) == ERROR_SUCCESS) {
                RegCloseKey(hKey);
                return std::wstring(buffer);
            }
            RegCloseKey(hKey);
        }
    }
    return L"";
}

int GetPidByName(const std::wstring& processName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe = { sizeof(PROCESSENTRY32W) };
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (processName == pe.szExeFile) {
                CloseHandle(hSnap);
                return pe.th32ProcessID;
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    return 0;
}

void ForceKillProcess(const std::wstring& processName) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe = { sizeof(PROCESSENTRY32W) };
    if (Process32FirstW(hSnap, &pe)) {
        do {
            if (processName == pe.szExeFile) {
                HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (hProc) {
                    TerminateProcess(hProc, 0);
                    CloseHandle(hProc);
                    std::wcout << L"Process " << processName << L" terminated.\n";
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
}

bool ControlVMwareService(const std::wstring& serviceName, DWORD controlCode) {
    SC_HANDLE hSCM = OpenSCManagerW(NULL, NULL, SC_MANAGER_ALL_ACCESS);
    if (!hSCM) return false;
    SC_HANDLE hService = OpenServiceW(hSCM, serviceName.c_str(), SERVICE_STOP | SERVICE_START | SERVICE_QUERY_STATUS);
    if (!hService) { CloseHandle(hSCM); return false; }

    SERVICE_STATUS_PROCESS ssp;
    if (controlCode == SERVICE_CONTROL_STOP) {
        ControlService(hService, SERVICE_CONTROL_STOP, (LPSERVICE_STATUS)&ssp);
    } else if (controlCode == 0x00000001) { 
        StartServiceW(hService, 0, NULL);
    }
    CloseHandle(hService);
    CloseHandle(hSCM);
    return true;
}

void RestoreFile(const fs::path& backupFile, const fs::path& targetFile) {
    if (!fs::exists(backupFile)) {
        std::cout << "Warning: Backup for " << targetFile.filename().string() << " not found. Skipping.\n";
        return;
    }
    SetFileAttributesW(targetFile.wstring().c_str(), FILE_ATTRIBUTE_NORMAL);
    fs::copy_file(backupFile, targetFile, fs::copy_options::overwrite_existing);
    fs::last_write_time(targetFile, fs::last_write_time(backupFile));
    std::cout << "Successfully restored original: " << targetFile.filename().string() << "\n";
}

int main() {
    std::cout << "=== " << PROJECT_NAME << " v" << VERSION << " (" << COPYRIGHT << ") ===\n\n";
    VMwareInfo v;

    fs::path currentDir = GetCurrentExecutableDirectory();
    if (currentDir.filename() == "macOS-unlocker") {
        v.baseAppDir = currentDir;
    } else {
        v.baseAppDir = currentDir / "macOS-unlocker";
    }
    v.backDir = v.baseAppDir / "backup";

    std::wstring installPath = GetVMwareInstallPath();
    if (installPath.empty()) {
        std::cerr << "Critical Error: VMware folder not found in registry.\n";
        std::cout << "\nPress Enter to exit...";
        std::cin.get();
        return 1;
    }

    fs::path baseDir(installPath);
    v.pathVMwareBase = baseDir / "vmwarebase.dll";
    v.pathVMXDefault = baseDir / "x64" / "vmware-vmx.exe";
    v.pathVMXDebug   = baseDir / "x64" / "vmware-vmx-debug.exe";

    if (GetPidByName(v.workstation) || GetPidByName(v.player) || GetPidByName(v.vmxDefault)) {
        std::cerr << "Critical Error: Close VMware before running the uninstaller!\n";
        std::cout << "\nPress Enter to exit...";
        std::cin.get();
        return 1;
    }

    std::cout << "Stopping VMware background tasks for restoration...\n";
    ControlVMwareService(v.hostD, SERVICE_CONTROL_STOP);
    ControlVMwareService(v.usbD, SERVICE_CONTROL_STOP);
    ControlVMwareService(v.authD, SERVICE_CONTROL_STOP);
    ForceKillProcess(v.tray);
    ForceKillProcess(v.shellExt);

    std::cout << "\nRestoring original files from backups...\n";
    RestoreFile(v.backDir / "vmwarebase.dll", v.pathVMwareBase);
    RestoreFile(v.backDir / "vmware-vmx.exe", v.pathVMXDefault);
    RestoreFile(v.backDir / "vmware-vmx-debug.exe", v.pathVMXDebug);

    std::cout << "\nStarting VMware core services back up...\n";
    ControlVMwareService(v.authD, 0x00000001);
    ControlVMwareService(v.usbD, 0x00000001);
    ControlVMwareService(v.hostD, 0x00000001);

    std::cout << "\n=== SUCCESS: VMware restored to factory default state. ===\n";

    std::cout << "\nPress Enter to exit...";
    std::cin.clear();
    std::cin.get();

    return 0;
}