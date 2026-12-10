#pragma once
#include <windows.h>
#include <shellapi.h>
#include <string>

namespace elka {
struct TrayApi {
    decltype(&Shell_NotifyIconW) notify=&Shell_NotifyIconW;
    decltype(&SetTimer) setTimer=&SetTimer;
    decltype(&KillTimer) killTimer=&KillTimer;
};
class TrayIcon {
    TrayApi api;HWND window=nullptr;HICON icon=nullptr;UINT callback=0;UINT_PTR timer=0;
    unsigned retry=0;bool available=false;std::wstring tip=L"Elka Multi-Launch";
    void CancelTimer();
    void ScheduleRetry();
public:
    static constexpr UINT_PTR RetryTimer=0x454c;
    explicit TrayIcon(TrayApi calls={}):api(calls){}
    ~TrayIcon(){Remove();}
    TrayIcon(const TrayIcon&)=delete;TrayIcon& operator=(const TrayIcon&)=delete;
    void Attach(HWND owner,UINT message,HICON image){window=owner;callback=message;icon=image;}
    bool Ensure(bool newAttempt=true);
    bool OnTimer(UINT_PTR id);
    void SetPaused(bool paused){tip=paused?L"Elka Multi-Launch · paused":L"Elka Multi-Launch · monitoring";}
    bool Available()const{return available;}
    bool Retrying()const{return timer!=0;}
    bool Matches(WPARAM w,LPARAM l)const{return HIWORD(l)==1||(!HIWORD(l)&&w==1);}
    void Remove();
};
}
