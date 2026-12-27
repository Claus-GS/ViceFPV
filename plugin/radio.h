// The radio: an EdgeTX or OpenTX one in USB joystick mode, read straight from Windows' HID driver. No thread, no window,
// no DirectInput or XInput: a read is left waiting, and each frame takes what has come in. It is opened for shared use,
// so the game and other programs see the radio as before. Script thread only.
#pragma once
#include <windows.h>

extern "C" {  // (MinGW's header doesn't say so itself)
#include <hidsdi.h>
}
#include <setupapi.h>

#include <cstdint>
#include <cwchar>
#include <cwctype>

class RadioPort {
public:
    static constexpr int kChannels = 8;  // CH1 to CH8: X, Y, Z, Rx, Ry, Rz, slider, dial

    bool open(uint32_t vendor, uint32_t product) {
        close();
        wchar_t id[32];
        swprintf(id, 32, L"vid_%04x&pid_%04x", vendor & 0xFFFF, product & 0xFFFF);
        GUID hid;
        HidD_GetHidGuid(&hid);
        HDEVINFO all = SetupDiGetClassDevsW(&hid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
        if (all == INVALID_HANDLE_VALUE) return false;
        SP_DEVICE_INTERFACE_DATA one{};
        one.cbSize = sizeof(one);
        for (DWORD i = 0; !isOpen() && SetupDiEnumDeviceInterfaces(all, nullptr, &hid, i, &one); i++) {
            alignas(8) BYTE room[1024];
            auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(room);
            detail->cbSize = sizeof(*detail);
            if (!SetupDiGetDeviceInterfaceDetailW(all, &one, detail, sizeof(room), nullptr, nullptr)) continue;
            wchar_t* path = detail->DevicePath;
            for (wchar_t* p = path; *p; p++) *p = static_cast<wchar_t>(towlower(*p));
            if (wcsstr(path, id)) take(path);  // (no other device is opened)
        }
        SetupDiDestroyDeviceInfoList(all);
        return isOpen();
    }

    void close() {
        if (port_ != INVALID_HANDLE_VALUE) {
            if (waiting_) {
                DWORD n;
                CancelIoEx(port_, &read_);
                GetOverlappedResult(port_, &read_, &n, TRUE);  // (its buffer is this object's: not before it is done)
            }
            CloseHandle(port_);
        }
        if (read_.hEvent) CloseHandle(read_.hEvent);
        if (shape_) HidD_FreePreparsedData(shape_);
        port_ = INVALID_HANDLE_VALUE, read_ = {}, shape_ = nullptr, waiting_ = heard_ = false;
    }

    bool isOpen() const { return port_ != INVALID_HANDLE_VALUE; }
    bool heard() const { return heard_; }                  // a report has come in
    float channel(int i) const { return channels_[i]; }    // -1 to 1; I from 0

    // Takes in what the radio has sent since the last call. False: it is gone.
    bool poll() {
        if (!isOpen()) return false;
        for (int i = 0; i < kQueue + 2; i++) {
            DWORD n = 0;
            if (!waiting_) {
                const HANDLE event = read_.hEvent;
                read_ = {}, read_.hEvent = event;
                if (!ReadFile(port_, report_, size_, nullptr, &read_) && GetLastError() != ERROR_IO_PENDING)
                    return close(), false;
                waiting_ = true;
            }
            if (!GetOverlappedResult(port_, &read_, &n, FALSE)) {
                if (GetLastError() == ERROR_IO_INCOMPLETE) return true;
                waiting_ = false;
                return close(), false;
            }
            waiting_ = false;
            understand(n);
        }
        return true;
    }

private:
    static constexpr int kQueue = 2;  // the fewest reports Windows keeps: the newest ones, so nothing old is flown by
    static constexpr USAGE kDesktop = 1, kFirst = 0x30;

    void take(const wchar_t* path) {
        port_ = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                            FILE_FLAG_OVERLAPPED, nullptr);
        if (port_ == INVALID_HANDLE_VALUE) return;
        HIDP_CAPS caps{};
        read_.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!read_.hEvent || !HidD_GetPreparsedData(port_, &shape_) ||
            HidP_GetCaps(shape_, &caps) != HIDP_STATUS_SUCCESS || caps.InputReportByteLength > sizeof(report_) ||
            !ranges()) {
            close();
            return;
        }
        size_ = caps.InputReportByteLength;
        HidD_SetNumInputBuffers(port_, kQueue);
    }

    bool ranges() {
        int found = 0;
        for (int i = 0; i < kChannels; i++) {
            HIDP_VALUE_CAPS v[4];
            USHORT n = 4;
            most_[i] = 0, channels_[i] = 0;
            const auto got = HidP_GetSpecificValueCaps(HidP_Input, kDesktop, 0, static_cast<USAGE>(kFirst + i), v, &n, shape_);
            if (got != HIDP_STATUS_SUCCESS || !n || v[0].LogicalMax <= v[0].LogicalMin) continue;
            least_[i] = v[0].LogicalMin, most_[i] = v[0].LogicalMax, found++;
        }
        return found >= 4;
    }

    void understand(DWORD length) {
        for (int i = 0; i < kChannels; i++) {
            ULONG raw = 0;
            if (most_[i] <= least_[i] || HidP_GetUsageValue(HidP_Input, kDesktop, 0, static_cast<USAGE>(kFirst + i), &raw,
                                             shape_, report_, length) != HIDP_STATUS_SUCCESS)
                continue;
            const float v = 2.f * float(LONG(raw) - least_[i]) / float(most_[i] - least_[i]) - 1;
            channels_[i] = v < -1 ? -1 : v > 1 ? 1 : v;
            heard_ = true;
        }
    }

    HANDLE port_ = INVALID_HANDLE_VALUE;
    OVERLAPPED read_{};
    PHIDP_PREPARSED_DATA shape_ = nullptr;
    bool waiting_ = false, heard_ = false;
    USHORT size_ = 0;
    LONG least_[kChannels] = {}, most_[kChannels] = {};
    float channels_[kChannels] = {};
    char report_[256];
};
