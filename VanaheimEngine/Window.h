#pragma once
#include <string>
#include <functional>
#include <vector>

class Window final
{
	public:
		Window(const std::string& pName, HINSTANCE instance);
		~Window();

		Window(const Window&) = delete;
		Window& operator=(const Window&) = delete;
		Window(Window&&) = delete;
		Window& operator=(Window&&) = delete;

		const HWND& GetWindowHandle() const { return m_Window; }
		float GetAscpectRatio() const { return float(m_Width) / float(m_Height); }
		int GetWindowWidth() const { return m_Width; }
		int GetWindowHeight() const { return m_Height; }

		void SetFullScreen(const bool setFullScreen);
		bool GetIsFullScreen() const;

		std::vector<std::wstring> TakeDrops(){
            std::vector<std::wstring> batch;
            batch.swap(m_drops);
            return batch;
        }
        std::function<bool()> confirmClose;
        void MinimizeWindow();
		void MaximizeWindow(const bool restore);

	private:
		std::vector<std::wstring> m_drops;
        std::string m_Name;
		int m_Height;
		int m_Width;
		HINSTANCE m_Instance;
		HWND m_Window;

		void CreateClass();
		void CreateShowWindow();

		static LRESULT CALLBACK WindowProcedureStatic(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
		LRESULT CALLBACK WindowProcedure(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
		
		void GetSize();
};