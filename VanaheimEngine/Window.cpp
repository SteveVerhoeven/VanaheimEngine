#include "VanaheimPCH.h"
#include "Window.h"
#include <shellapi.h>
#pragma comment(lib,"Shell32.lib")

// Vanaheim includes
#include "resource.h"
#include "Graphics.h"

// ImGui
#include "backends\imgui_impl_dx11.h"
#include "backends\imgui_impl_win32.h"

Window::Window(const std::string& name, HINSTANCE instance)
	   : m_Name(name)
	   , m_Instance(instance)
	   , m_Window()
{
	GetSize();
	CreateClass();
	CreateShowWindow();
}
Window::~Window()
{
	DestroyWindow(m_Window);
}

void Window::SetFullScreen(const bool setFullScreen)
{ Locator::GetGraphicsService()->SetFullscreen(setFullScreen); }
bool Window::GetIsFullScreen() const
{ return Locator::GetGraphicsService()->GetIsFullscreen(); }

void Window::MinimizeWindow()
{
	PostMessage(m_Window, WM_SYSCOMMAND, SC_MINIMIZE, 0);
}
void Window::MaximizeWindow(const bool restore)
{
	if (restore)
		PostMessage(m_Window, WM_SYSCOMMAND, SC_RESTORE, 0);
	else
		PostMessage(m_Window, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
}

void Window::CreateClass()
{
	// WNDCLASSEX - Reference: https://docs.microsoft.com/en-us/windows/win32/api/winuser/ns-winuser-wndclassexa
	WNDCLASSEX wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_OWNDC;
	wc.lpfnWndProc = WindowProcedureStatic;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = m_Instance;
	wc.hIcon = static_cast<HICON>(LoadImage(m_Instance, MAKEINTRESOURCE(IDI_ICON1), IMAGE_ICON, 32, 32, 0));
	wc.hCursor = nullptr;
	wc.hbrBackground = nullptr;
	wc.lpszMenuName = nullptr;
	wc.lpszClassName = m_Name.c_str();
	wc.hIconSm = static_cast<HICON>(LoadImage(m_Instance, MAKEINTRESOURCE(IDI_ICON1), IMAGE_ICON, 16, 16, 0));

	// RegisterClassEx - Reference: https://docs.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerclassexa
	RegisterClassEx(&wc);
}
void Window::CreateShowWindow()
{
	// Change the size of the actual user window
	RECT windowRect{};
	windowRect.left = 0;
	windowRect.right = m_Width + windowRect.left;
	windowRect.top = 0;
	windowRect.bottom = m_Height + windowRect.top;
	//DWORD     dwStyleAdjustWindowRect = WS_CAPTION | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU;
	DWORD     dwStyleAdjustWindowRect = WS_BORDER;
	AdjustWindowRect(&windowRect, dwStyleAdjustWindowRect, FALSE);

	// CreateWindowA - Reference: https://docs.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-createwindowa
	LPCSTR    lpClassName = m_Name.c_str();
	LPCSTR    lpWindowName = m_Name.c_str();
	/** Window Styles - Reference: https://docs.microsoft.com/en-us/windows/win32/winmsg/window-styles
		WS_CAPTION: The window has a title bar (includes the WS_BORDER style).
		WS_MINIMIZEBOX: The window has a minimize button. Cannot be combined with the WS_EX_CONTEXTHELP style. The WS_SYSMENU style must also be specified.
		WS_SYSMENU: The window has a window menu on its title bar. The WS_CAPTION style must also be specified.
	*/
	DWORD     dwStyle = dwStyleAdjustWindowRect;
	int       X = CW_USEDEFAULT;
	int       Y = CW_USEDEFAULT;
	int       nWidth = windowRect.right - windowRect.left;
	int       nHeight = windowRect.bottom - windowRect.top;
	HWND      hWndParent = nullptr;
	HMENU     hMenu = nullptr;
	HINSTANCE hInst = m_Instance;
	LPVOID    lpParam = this;
	m_Window = CreateWindow(lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight, hWndParent, hMenu, hInst, lpParam);

	// ShowWindow
	SetWindowLong(m_Window, GWL_STYLE, 0);

	// ShowWindow - Reference: https://docs.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-showwindow
	ShowWindow(m_Window, SW_SHOWDEFAULT);
    DragAcceptFiles(m_Window,TRUE);
}

LRESULT Window::WindowProcedureStatic(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	// WM_CREATE - Reference: https://docs.microsoft.com/en-us/windows/win32/winmsg/wm-create
	if (msg == WM_CREATE)
	{
		CREATESTRUCT* pCS = reinterpret_cast<CREATESTRUCT*>(lParam);
		Window* pWindow{ reinterpret_cast<Window*>(pCS->lpCreateParams) };
		SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG>(pCS->lpCreateParams));
		if (pWindow)
			return pWindow->WindowProcedure(hWnd, msg, wParam, lParam);
	}
	else
	{
		Window* pWindow{ reinterpret_cast<Window*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA)) };
		if (pWindow) 
			return pWindow->WindowProcedure(hWnd, msg, wParam, lParam);
	}

	return DefWindowProc(hWnd, msg, wParam, lParam);
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
LRESULT Window::WindowProcedure(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
		return true;

	switch (msg)
	{
		case WM_DROPFILES:
        {
            auto files=reinterpret_cast<HDROP>(wParam);
            auto count=DragQueryFileW(files,0xffffffffu,nullptr,0);
            for(UINT i=0;i<count && m_drops.size()<64;i++){
                auto length=DragQueryFileW(files,i,nullptr,0);
                if(!length || length>=32768)continue;
                std::wstring path(length+1,L'\0');
                if(DragQueryFileW(files,i,path.data(),length+1)==length){
                    path.resize(length);
                    m_drops.push_back(std::move(path));
                }
            }
            DragFinish(files);
            return 0;
        }
        case WM_CLOSE:
		{
			if(!confirmClose || confirmClose())PostQuitMessage(69);
            return 0;
		}
	}
	return DefWindowProc(hWnd, msg, wParam, lParam);
}

void Window::GetSize()
{
	HWND desktopWindowHandle = GetDesktopWindow();
	HMONITOR monitor = MonitorFromWindow(desktopWindowHandle, MONITOR_DEFAULTTONEAREST);
	MONITORINFO info{};
	info.cbSize = sizeof(MONITORINFO);
	if (GetEnvironmentVariableA("VANAHEIM_SMOKE", nullptr, 0) || !GetMonitorInfo(monitor, &info))
	{
		m_Width = 960;
		m_Height = 540;
		return;
	}
	m_Width = info.rcMonitor.right - info.rcMonitor.left;
	m_Height = info.rcMonitor.bottom - info.rcMonitor.top;
}