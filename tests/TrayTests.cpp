#define ELKA_TRAY_TEST
#include "../src/Main.cpp"
#include <stdexcept>

namespace {
struct ShellFixture {
    bool ready=false,exists=false,version4=true,timerFails=false,valid=true;
    unsigned adds=0,modifies=0,deletes=0;UINT_PTR timer=0;std::vector<UINT> delays;std::wstring tip;
};
thread_local ShellFixture shell;
BOOL WINAPI Notify(DWORD action,PNOTIFYICONDATAW data){
    shell.valid=shell.valid&&data->cbSize==sizeof(*data)&&data->hWnd&&data->uID==1;
    if(action==NIM_DELETE){++shell.deletes;shell.exists=false;return TRUE;}
    if(action==NIM_SETVERSION)return shell.ready&&shell.exists&&shell.version4&&data->uVersion==NOTIFYICON_VERSION_4;
    shell.valid=shell.valid&&data->hIcon&&data->uCallbackMessage==TrayMessage&&(data->uFlags&(NIF_ICON|NIF_MESSAGE|NIF_TIP))==(NIF_ICON|NIF_MESSAGE|NIF_TIP);shell.tip=data->szTip;
    if(action==NIM_MODIFY){++shell.modifies;return shell.ready&&shell.exists;}
    if(action==NIM_ADD){++shell.adds;if(!shell.ready||shell.exists)return FALSE;shell.exists=true;return TRUE;}return FALSE;
}
UINT_PTR WINAPI StartTimer(HWND,UINT_PTR id,UINT ms,TIMERPROC){shell.delays.push_back(ms);if(shell.timerFails)return 0;shell.valid=shell.valid&&shell.timer==0;shell.timer=id;return id;}
BOOL WINAPI StopTimer(HWND,UINT_PTR id){shell.valid=shell.valid&&shell.timer==id;shell.timer=0;return TRUE;}
elka::TrayApi FakeApi(){return {Notify,StartTimer,StopTimer};}
}
int TrayChecks(){
    int count=0;auto check=[&](bool good,const char* message){++count;if(!good)throw std::runtime_error(message);};shell={};
    {
        elka::TrayIcon icon(FakeApi());icon.Attach(reinterpret_cast<HWND>(1),TrayMessage,LoadIconW(nullptr,IDI_APPLICATION));
        check(!icon.Ensure()&&!icon.Available()&&icon.Retrying()&&shell.delays==std::vector<UINT>{1000},"failed tray startup schedules a single temporary retry");
        auto attempts=shell.adds;check(!icon.OnTimer(999)&&shell.adds==attempts,"unrelated timer messages never touch the tray");
        shell.ready=true;check(icon.OnTimer(elka::TrayIcon::RetryTimer)&&icon.Available()&&!icon.Retrying()&&!shell.timer,"delayed Windows tray availability recovers and cancels the retry timer");
        attempts=shell.adds;check(icon.Ensure()&&shell.adds==attempts,"an existing icon is adopted instead of being added twice");
        icon.SetPaused(true);check(icon.Ensure()&&shell.tip.find(L"paused")!=shell.tip.npos,"tooltip state survives re-registration");
        check(icon.Matches(0,MAKELPARAM(WM_CONTEXTMENU,1))&&!icon.Matches(0,MAKELPARAM(WM_CONTEXTMENU,2)),"version four callbacks validate the icon identifier");
        shell.exists=false;check(icon.Ensure()&&shell.adds==attempts+1,"Explorer icon loss recreates the same icon identity");
        shell.ready=false;shell.exists=false;check(!icon.Ensure()&&!icon.Available(),"a stale success flag cannot allow hiding after the shell disappears");
        auto start=shell.delays.size();for(int i=0;i<6;++i)check(icon.OnTimer(elka::TrayIcon::RetryTimer),"scheduled recovery retry is handled");
        check(!icon.Retrying()&&!shell.timer&&shell.delays.size()==start+5,"unavailable tray stops retries after the bounded retry sequence");
        const std::vector<UINT> expected{1000,2000,4000,8000,15000,30000};check(std::vector<UINT>(shell.delays.end()-6,shell.delays.end())==expected,"recovery backs off and uses only one minute of timer intervals");
        attempts=shell.adds;check(!icon.OnTimer(elka::TrayIcon::RetryTimer)&&shell.adds==attempts,"queued timer messages after cancellation do not start idle work");
        shell.ready=true;shell.version4=false;check(icon.Ensure()&&!icon.Retrying()&&icon.Matches(1,WM_RBUTTONUP)&&!icon.Matches(2,WM_RBUTTONUP),"manual retry recovers after exhaustion and supports legacy shell callbacks");
        check(icon.Matches(0,MAKELPARAM(WM_CONTEXTMENU,1)),"failed version negotiation also accepts an existing version four icon");
        icon.Remove();check(!shell.exists&&!shell.timer&&!icon.Available(),"exit removes the icon and retry timer");auto removed=shell.deletes;icon.Remove();check(shell.deletes==removed,"cleanup is idempotent");
    }
    check(shell.valid,"all tray operations keep a single identity and at most one timer");
    shell={};shell.timerFails=true;{elka::TrayIcon icon(FakeApi());icon.Attach(reinterpret_cast<HWND>(1),TrayMessage,LoadIconW(nullptr,IDI_APPLICATION));check(!icon.Ensure()&&!icon.Retrying(),"timer creation failure leaves the unavailable tray state explicit");}
    shell={};{elka::TrayIcon icon(FakeApi());icon.Attach(reinterpret_cast<HWND>(1),TrayMessage,LoadIconW(nullptr,IDI_APPLICATION));icon.Ensure();}check(!shell.timer&&shell.deletes==1,"destruction during recovery cancels the pending retry");return count;
}
int TrayNativeChecks(){
    int count=0;std::exception_ptr failure;std::thread worker([&]{auto desktop=CreateDesktopW((L"ElkaTrayTest-"+std::to_wstring(GetCurrentProcessId())).c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);auto original=GetThreadDesktop(GetCurrentThreadId());bool initialized=false;
        try{auto check=[&](bool good,const char* message){++count;if(!good)throw std::runtime_error(message);};check(desktop&&SetThreadDesktop(desktop),"create inactive tray-recovery test desktop");CoInitializeEx(nullptr,COINIT_MULTITHREADED);initialized=true;shell={};
            auto dir=(std::filesystem::path(elka::Parent(elka::ExePath()))/L"tray-native-tests").wstring();MainWindow main(dir,true,FakeApi());check(main.Create(L"Tray recovery fixture",1120,760,nullptr,true)!=nullptr,"create actual main window with isolated settings");
            main.ShowInitial(true);check(IsWindowVisible(main.hwnd)&&main.Value(Hide)==L"Retry tray","failed quiet startup keeps the real main window accessible");
            main.Close();check(IsWindowVisible(main.hwnd),"Hide cannot hide the real window while the notification area is unavailable");
            shell.ready=true;SendMessageW(main.hwnd,WM_TIMER,elka::TrayIcon::RetryTimer,0);check(shell.exists&&!shell.timer&&main.Value(Hide)==L"Hide to tray","a successful retry restores the main-window controls without an idle timer");
            main.Close();check(!IsWindowVisible(main.hwnd),"Hide verifies an existing tray icon then hides successfully");
            auto adds=shell.adds;SendMessageW(main.hwnd,RegisterWindowMessageW(L"TaskbarCreated"),0,0);check(!IsWindowVisible(main.hwnd)&&shell.adds==adds,"duplicate taskbar/DPI broadcasts retain one icon and the hidden state");
            shell.exists=false;shell.ready=false;SendMessageW(main.hwnd,RegisterWindowMessageW(L"TaskbarCreated"),0,0);check(IsWindowVisible(main.hwnd)&&shell.timer,"an Explorer outage restores window access and starts bounded recovery");
            main.Command(ExitButton,BN_CLICKED);check(!IsWindow(main.hwnd)&&!shell.timer,"main-window Exit closes cleanly even when no tray exists");
            MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT)continue;TranslateMessage(&msg);DispatchMessageW(&msg);}check(shell.valid,"native recovery uses only the intended icon and timer");
        }catch(...){failure=std::current_exception();}if(initialized)CoUninitialize();SetThreadDesktop(original);if(desktop)CloseDesktop(desktop);
    });worker.join();if(failure)std::rethrow_exception(failure);return count;
}
