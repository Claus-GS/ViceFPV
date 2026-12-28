// Stand-ins for hid.dll and setupapi.dll (built twice): one EdgeTX radio whose reports come through a named pipe. The
// report is as EdgeTX's own source lays it out: 1 byte id, 3 of buttons, 8 channels of 16 bits, 0 to 2048.
#include <windows.h>

extern "C" {  // (MinGW's header doesn't say so itself)
#include <hidsdi.h>
}
#include <setupapi.h>

#include <cstdint>
#include <cstring>
#include <cwchar>
#define API extern "C" __declspec(dllexport)
#ifdef FAKE_SETUPAPI
API HDEVINFO WINAPI TestGetClassDevs(const GUID*, PCWSTR, HWND, DWORD) { return reinterpret_cast<HDEVINFO>(1); }
API BOOL WINAPI TestEnum(HDEVINFO, void*, const GUID*, DWORD i, void*) { return i < 2; }
API BOOL WINAPI TestDetail(HDEVINFO, void*, SP_DEVICE_INTERFACE_DETAIL_DATA_W* d, DWORD, DWORD*, void*) {
    static int n;
    wcscpy(d->DevicePath, n++ % 2 ? L"\\\\.\\pipe\\HID#VID_1209&PID_4F54" : L"\\\\.\\pipe\\HID#VID_054C&PID_0CE6");
    return TRUE;
}
// On USB: a mouse, and the radio while it is in storage mode
API BOOL WINAPI TestEnumInfo(HDEVINFO, DWORD i, void*) { return i < 2; }
API BOOL WINAPI TestInstance(HDEVINFO, void*, WCHAR* name, DWORD, DWORD*) {
    static int n;
    return wcscpy(name, n++ % 2 ? L"USB\\VID_0483&PID_5720\\1" : L"USB\\VID_046D&PID_C077\\1"), TRUE;
}
API BOOL WINAPI TestDestroy(HDEVINFO) { return TRUE; }
#else
API void WINAPI TestGuid(GUID*) {}
API BOOLEAN WINAPI TestPrep(HANDLE, PHIDP_PREPARSED_DATA* p) { return *p = reinterpret_cast<PHIDP_PREPARSED_DATA>(1), TRUE; }
API BOOLEAN WINAPI TestFree(PHIDP_PREPARSED_DATA) { return TRUE; }
API BOOLEAN WINAPI TestBuffers(HANDLE, ULONG n) { return n >= 2; }
API NTSTATUS WINAPI TestCaps(PHIDP_PREPARSED_DATA, HIDP_CAPS* c) { return c->InputReportByteLength = 20, HIDP_STATUS_SUCCESS; }
API NTSTATUS WINAPI TestValueCaps(HIDP_REPORT_TYPE, USAGE, USHORT, USAGE, HIDP_VALUE_CAPS* v, USHORT* n, PHIDP_PREPARSED_DATA) {
    return *n = 1, v->LogicalMin = 0, v->LogicalMax = 2048, HIDP_STATUS_SUCCESS;
}
API NTSTATUS WINAPI TestValue(HIDP_REPORT_TYPE, USAGE, USHORT, USAGE u, ULONG* v, PHIDP_PREPARSED_DATA, char* r, ULONG n) {
    if (n != 20) return HIDP_STATUS_INVALID_REPORT_LENGTH;
    uint16_t raw;
    memcpy(&raw, r + 4 + 2 * (u - 0x30), 2);
    return *v = raw, HIDP_STATUS_SUCCESS;
}
API NTSTATUS WINAPI TestUsages(HIDP_REPORT_TYPE, USAGE page, USHORT, USAGE* to, ULONG* n, PHIDP_PREPARSED_DATA, char* r, ULONG size) {
    if (size != 20 || page != 9) return HIDP_STATUS_USAGE_NOT_FOUND;
    *n = 0;
    for (int i = 0; i < 24; i++) if (r[1 + i / 8] >> (i % 8) & 1) to[(*n)++] = USAGE(i + 1);
    return HIDP_STATUS_SUCCESS;
}
#endif
