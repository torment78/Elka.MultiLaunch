#include "TrayIcon.h"
#include <iterator>

namespace elka {
void TrayIcon::CancelTimer(){if(timer&&window)api.killTimer(window,timer);timer=0;}
void TrayIcon::ScheduleRetry(){
    // Only failed registration creates a timer. The six retries end after one minute.
    static constexpr UINT delays[]{1000,2000,4000,8000,15000,30000};
    if(!timer&&retry<std::size(delays))timer=api.setTimer(window,RetryTimer,delays[retry++],nullptr);
}
bool TrayIcon::Ensure(bool newAttempt){
    if(!window)return false;if(newAttempt){CancelTimer();retry=0;}
    NOTIFYICONDATAW data{sizeof(data)};data.hWnd=window;data.uID=1;data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;data.uCallbackMessage=callback;data.hIcon=icon;wcscpy_s(data.szTip,tip.c_str());
    // A taskbar/DPI notification can arrive while the icon already exists. Adopt it
    // with MODIFY before ADD so a duplicate registration never becomes a false failure.
    available=api.notify(NIM_MODIFY,&data)!=FALSE;
    if(!available)available=api.notify(NIM_ADD,&data)!=FALSE;
    if(available){CancelTimer();retry=0;data.uVersion=NOTIFYICON_VERSION_4;api.notify(NIM_SETVERSION,&data);}
    else ScheduleRetry();return available;
}
bool TrayIcon::OnTimer(UINT_PTR id){if(!timer||id!=timer)return false;CancelTimer();Ensure(false);return true;}
void TrayIcon::Remove(){CancelTimer();if(window){NOTIFYICONDATAW data{sizeof(data)};data.hWnd=window;data.uID=1;api.notify(NIM_DELETE,&data);}window=nullptr;available=false;retry=0;}
}
