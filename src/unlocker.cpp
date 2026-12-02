/*vlad-projects
macOS unlocker-this util unlock macOS on VMware
                        DICLAIMER
Python macOS unlocker broke your VMware and python macOS unlocker use version on VMware 12-15.
Python unlocker this Scripts call kernel panic on VMware (kernel panic)-this macOS panic or Linux panic.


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
#include <fstream>
#include <algorithm>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <windows.h>
#include <tlhelp32.h>
#include <bcrypt.h>

#pragma comment(lib, "bcrypt.lib")

namespace fs = std::filesystem;

const std::string VERSION = "4.2.8";
const std::string PROJECT_NAME = "macOS Unlocker";
const std::string COPYRIGHT = "© 2026 vlad-projects";

const std::string OSK0_DATA = "ourhardworkbythesewordsguardedpl";
const std::string OSK1_DATA = "easedontsteal(c)AppleComputerInc";

struct VMwareInfo {
    fs::path baseAppDir;
    fs::path backDir;
    fs::path pathVMwareBase;
    fs::path pathVMXDefault;
    fs::path pathVMXDebug;
    fs::path pathVMXStats;
    
    std::wstring workstation = L"vmware.exe";
    std::wstring player      = L"vmplayer.exe";
    std::wstring vmxDefault  = L"vmware-vmx.exe";
    std::wstring tray        = L"vmware-tray.exe";
    std::wstring shellExt    = L"vmware-shell-ext-thunker.exe";

    std::wstring authD = L"VMAuthdService";
    std::wstring hostD = L"VMwareHostd";
    std::wstring usbD  = L"VMUSBArbService";
};

#pragma pack(push, 1)
struct SMCKey {
    char key[4];
    uint8_t length;
    char dataType[4];
    uint8_t flag;
    uint8_t padding[6];
    uint64_t ptrFunc;
    uint8_t data[48];
};
#pragma pack(pop)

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

    wchar_t envBuffer[MAX_PATH];
    if (GetEnvironmentVariableW(L"ProgramFiles(x86)", envBuffer, MAX_PATH) > 0) {
        fs::path p = fs::path(envBuffer) / "VMware" / "VMware Workstation";
        if (fs::exists(p)) return p.wstring();
    }
    if (GetEnvironmentVariableW(L"ProgramFiles", envBuffer, MAX_PATH) > 0) {
        fs::path p = fs::path(envBuffer) / "VMware" / "VMware Workstation";
        if (fs::exists(p)) return p.wstring();
    }

    for (wchar_t drive = L'C'; drive <= L'Z'; ++drive) {
        std::wstring drivePath = std::wstring(1, drive) + L":\\Program Files (x86)\\VMware\\VMware Workstation";
        if (fs::exists(drivePath)) return drivePath;
        drivePath = std::wstring(1, drive) + L":\\Program Files\\VMware\\VMware Workstation";
        if (fs::exists(drivePath)) return drivePath;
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
                    std::wcout << L"Process " << processName << L" terminated successfully.\n";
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

std::vector<uint8_t> LoadFile(const fs::path& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file.is_open()) throw std::runtime_error("File not found: " + filename.string());
    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<uint8_t> buffer(size);
    file.read(reinterpret_cast<char*>(buffer.data()), size);
    return buffer;
}

void SaveFile(const fs::path& filename, const std::vector<uint8_t>& contents) {
    SetFileAttributesW(filename.wstring().c_str(), FILE_ATTRIBUTE_NORMAL);
    std::ofstream file(filename, std::ios::binary);
    file.write(reinterpret_cast<const char*>(contents.data()), contents.size());
    file.close();
    fs::permissions(filename, fs::perms::owner_read | fs::perms::group_read | fs::perms::others_read, fs::perm_options::replace);
    SetFileAttributesW(filename.wstring().c_str(), FILE_ATTRIBUTE_READONLY);
}

std::string GetSHA256(const std::vector<uint8_t>& contents) {
    BCRYPT_ALG_HANDLE hAlg = NULL; BCRYPT_HASH_HANDLE hHash = NULL;
    DWORD cbHashObj = 0, cbHash = 0, cbData = 0;
    BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, 0);
    BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PBYTE)&cbHashObj, sizeof(DWORD), &cbData, 0);
    BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PBYTE)&cbHash, sizeof(DWORD), &cbData, 0);
    std::vector<BYTE> hashObject(cbHashObj); std::vector<BYTE> hash(cbHash);
    BCryptCreateHash(hAlg, &hHash, hashObject.data(), cbHashObj, NULL, 0, 0);
    BCryptHashData(hHash, (PBYTE)contents.data(), contents.size(), 0);
    BCryptFinishHash(hHash, hash.data(), cbHash, 0);
    BCryptDestroyHash(hHash); BCryptCloseAlgorithmProvider(hAlg, 0);
    std::stringstream ss;
    for (BYTE b : hash) ss << std::hex << std::setw(2) << std::setfill('0') << (int)b;
    return ss.str();
}

void SafeBackup(const fs::path& src, const fs::path& dst) {
    if (!fs::exists(src)) return;
    fs::copy_file(src, dst, fs::copy_options::overwrite_existing);
    fs::last_write_time(dst, fs::last_write_time(src));
    std::wcout << L"Backup created: " << dst.filename().wstring() << std::endl;
}

bool DataCompare(const uint8_t* data, const uint8_t* pattern, const char* mask) {
    for (; *mask; ++mask, ++data, ++pattern)
        if (*mask == 'x' && *data != *pattern) return false;
    return (*mask == 0);
}

void PatchGOS(std::vector<uint8_t>& buffer) {
    uint8_t pattern[] = { 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    const char* mask = "xxxx?xxx?xxxxxxxxxxxxxxxxxxxxxxx";
    int patchedCount = 0;
    for (size_t i = 0; i < buffer.size() - 32; ++i) {
        if (buffer[i] == 0x10 && DataCompare(&buffer[i], pattern, mask)) {
            size_t flagOffset = i + 32;
            buffer[flagOffset] |= 1; 
            patchedCount++;
        }
    }
    std::cout << "GOS Patch: Successfully activated " << patchedCount << " Darwin flags.\n";
}

void PatchSMC(std::vector<uint8_t>& buffer, const std::string& filename) {
    uint8_t keyKey[] = { 0x59, 0x45, 0x4B, 0x23, 0x04, 0x32, 0x33, 0x69, 0x75 }; 
    auto it = std::search(buffer.begin(), buffer.end(), keyKey, keyKey + 9);
    if (it == buffer.end()) return;
    
    size_t tableOffset = std::distance(buffer.begin(), it);
    uint64_t defaultHandler = 0;

    for (int i = 0; i < 120; ++i) {
        size_t offset = tableOffset + (i * sizeof(SMCKey));
        if (offset + sizeof(SMCKey) > buffer.size()) break;
        SMCKey* k = reinterpret_cast<SMCKey*>(&buffer[offset]);
        if (std::strncmp(k->key, "SKL+", 4) == 0) { 
            defaultHandler = k->ptrFunc;
            break;
        }
    }

    if (!defaultHandler) return;

    for (int i = 0; i < 120; ++i) {
        size_t offset = tableOffset + (i * sizeof(SMCKey));
        SMCKey* k = reinterpret_cast<SMCKey*>(&buffer[offset]);
        if (std::strncmp(k->key, "0KSO", 4) == 0) { 
            k->ptrFunc = defaultHandler;
            std::memcpy(k->data, OSK0_DATA.c_str(), 32);
        } else if (std::strncmp(k->key, "1KSO", 4) == 0) { 
            k->ptrFunc = defaultHandler;
            std::memcpy(k->data, OSK1_DATA.c_str(), 32);
        }
    }
    std::cout << "SMC Patch: OSK0/OSK1 structures for " << filename << " modified successfully.\n";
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

    fs::create_directories(v.baseAppDir);
    fs::create_directories(v.backDir);

    std::wstring installPath = GetVMwareInstallPath();
    if (!installPath.empty()) {
        fs::path baseDir(installPath);
        v.pathVMwareBase = baseDir / "vmwarebase.dll";
        v.pathVMXDefault = baseDir / "x64" / "vmware-vmx.exe";
        v.pathVMXDebug   = baseDir / "x64" / "vmware-vmx-debug.exe";
        v.pathVMXStats   = baseDir / "x64" / "vmware-vmx-stats.exe";
        std::wcout << L"VMware components located at: " << installPath << std::endl;
    } else {
        std::cerr << "Critical Error: Unable to detect VMware installation folder. Execution aborted.\n";
        return 1;
    }

    if (GetPidByName(v.workstation) || GetPidByName(v.player) || GetPidByName(v.vmxDefault)) {
        std::cerr << "Critical Error: Please close all VMware instances before running the patcher!\n";
        return 1;
    }

    std::cout << "Stopping VMware background tasks and core services...\n";
    ControlVMwareService(v.hostD, SERVICE_CONTROL_STOP);
    ControlVMwareService(v.usbD, SERVICE_CONTROL_STOP);
    ControlVMwareService(v.authD, SERVICE_CONTROL_STOP);
    ForceKillProcess(v.tray);
    ForceKillProcess(v.shellExt);

    std::cout << "\nCreating backups of original VMware components...\n";
    SafeBackup(v.pathVMwareBase, v.backDir / v.pathVMwareBase.filename());
    SafeBackup(v.pathVMXDefault, v.backDir / v.pathVMXDefault.filename());
    SafeBackup(v.pathVMXDebug, v.backDir / v.pathVMXDebug.filename());

    try {
        std::cout << "\nProcessing vmwarebase.dll...\n";
        auto baseBytes = LoadFile(v.pathVMwareBase);
        std::cout << "Original SHA256: " << GetSHA256(baseBytes) << "\n";
        PatchGOS(baseBytes);
        std::cout << "Patched SHA256:  " << GetSHA256(baseBytes) << "\n";
        SaveFile(v.pathVMwareBase, baseBytes);

        std::vector<fs::path> vmxFiles = { v.pathVMXDefault, v.pathVMXDebug };
        for (const auto& path : vmxFiles) {
            if (!fs::exists(path)) continue;
            std::cout << "\nProcessing " << path.filename().string() << "...\n";
            auto vmxBytes = LoadFile(path);
            std::cout << "Original SHA256: " << GetSHA256(vmxBytes) << "\n";
            PatchSMC(vmxBytes, path.filename().string());
            std::cout << "Patched SHA256:  " << GetSHA256(vmxBytes) << "\n";
            SaveFile(path, vmxBytes);
        }

    } catch (const std::exception& e) {
        std::cerr << "\nAn error occurred during runtime configuration: " << e.what() << "\n";
        return 1;
    }

    std::cout << "\nRestoring VMware core services...\n";
    ControlVMwareService(v.authD, 0x00000001);
    ControlVMwareService(v.usbD, 0x00000001);
    ControlVMwareService(v.hostD, 0x00000001);

    std::cout << "\nVMware unlocked. macOS environment initialization ready. ===\n";

    std::cout << "\nPress Enter to exit...";
    std::cin.clear(); 
    std::cin.sync();  
    std::cin.get();   

    return 0;
}