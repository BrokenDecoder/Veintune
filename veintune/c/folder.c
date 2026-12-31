// Windows' own dialog for choosing a folder.
#include <stddef.h>
#include <stdint.h>

#ifdef _WIN32
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>

// Asks for a folder and writes its path to `out` as UTF-8. Answers with its length; 0 when the
// listener changed their mind, -1 when it went wrong. It waits, so call it on a thread of its own.
int32_t veintune_folder_pick(uint8_t *out, size_t room) {
    // In front of Veintune when that is the window in use, so that the dialog cannot be lost behind it.
    HWND owner = GetForegroundWindow();
    DWORD process = 0;
    GetWindowThreadProcessId(owner, &process);
    if (process != GetCurrentProcessId()) owner = NULL;
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(com)) return -1;
    int32_t answer = -1;
    IFileOpenDialog *d = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d);
    if (SUCCEEDED(hr)) {
        DWORD how = 0;
        IShellItem *item = NULL;
        IFileOpenDialog_GetOptions(d, &how);
        IFileOpenDialog_SetOptions(d, how | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
        IFileOpenDialog_SetTitle(d, L"Choose your music folder");
        // Starts in Music, and after that where it was last.
        if (SUCCEEDED(SHGetKnownFolderItem(&FOLDERID_Music, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&item))) {
            IFileOpenDialog_SetDefaultFolder(d, item);
            IShellItem_Release(item);
            item = NULL;
        }
        hr = IFileOpenDialog_Show(d, owner);
        if (hr == HRESULT_FROM_WIN32(ERROR_CANCELLED)) answer = 0;
        if (SUCCEEDED(hr)) hr = IFileOpenDialog_GetResult(d, &item);
        if (SUCCEEDED(hr) && item) {
            PWSTR path = NULL;
            if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path))) {
                int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, path, (int)wcslen(path), (char *)out, (int)room, NULL, NULL);
                if (n > 0) answer = n;
                CoTaskMemFree(path);
            }
            IShellItem_Release(item);
        }
        IFileOpenDialog_Release(d);
    }
    CoUninitialize();
    return answer;
}
#else
int32_t veintune_folder_pick(uint8_t *out, size_t room) { (void)out; (void)room; return -1; }
#endif
