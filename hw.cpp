#include <windows.h> 
#include <gl/GL.h>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include "Interface.h"
#include "Data.h"
#include "Nodes.h"
#include <mgl2/mgl.h>

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "gdi32.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam
); // обработка сообщений виндоус

LRESULT WINAPI WndProc(
    HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler( // обработка сообщений имгуй
        hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE: // изм размера окна
        if (wParam != SIZE_MINIMIZED)
        {
            glViewport( 0, 0, LOWORD(lParam), HIWORD(lParam)
            );
        }
        return 0;
         
    case WM_SYSCOMMAND: // системные команды типа меню
        if ((wParam & 0xfff0) == SC_KEYMENU)
            return 0;
        break;

    case WM_DESTROY: // уничтожение окна
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProc(hWnd, msg, wParam, lParam); // если прога не обработала отдаем стандартному обработчику винды
}

int WINAPI WinMain( // точка входа в прилу
    HINSTANCE hInstance, // текущее
    HINSTANCE hPrevInstance, // предыдущее
    LPSTR lpCmdLine, // командная строка
    int nCmdShow // как показать окно
)
{   // класс окна
    WNDCLASSEX wc = {
        sizeof(WNDCLASSEX), CS_CLASSDC,WndProc, 0L, 0L, hInstance, NULL, NULL, NULL, NULL, L"DataProcessingWindow",NULL};

    RegisterClassEx(&wc);
    // создание окна
    HWND hwnd = CreateWindow(wc.lpszClassName,L"Data Processing Application", WS_OVERLAPPEDWINDOW, 100, 100, 1200, 800, NULL, NULL, wc.hInstance,NULL);

    HDC hdc = GetDC(hwnd);

    PIXELFORMATDESCRIPTOR pfd = {}; // формат пикселей
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32; // двойная буферицация глубина и цвет
    pfd.cDepthBits = 24;
    pfd.iLayerType = PFD_MAIN_PLANE;

    int pixelFormat = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pixelFormat, &pfd);

    HGLRC glContext = wglCreateContext(hdc); 
    wglMakeCurrent(hdc, glContext);
    // имгуй инициализируется
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    // шрифт
    ImFont* russianFont = io.Fonts->AddFontFromFileTTF( "D:\\engOOP\\hw\\NotoSans-Regular.ttf", 18.0f );

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplOpenGL3_Init("#version 130");

    {
        Interface appInterface;
        ShowWindow(hwnd, nCmdShow);
        UpdateWindow(hwnd);

        bool running = true;
        // цикл пррограммы
        //while (running)
        //{ // обработка соо виндоус
        //    MSG msg;

        //    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) // проверка наличия соо
        //    {
        //        TranslateMessage(&msg); // соо клавы в символы
        //        DispatchMessage(&msg); 

        //        if (msg.message == WM_QUIT)
        //            running = false;
        //    }

        //    if (!running)
        //        break;

        //    ImGui_ImplOpenGL3_NewFrame();
        //    ImGui_ImplWin32_NewFrame();
        //    ImGui::NewFrame();

        //    appInterface.draw();  // вызываем создание всего и отрисовку

        //    glClearColor(0.10f, 0.10f, 0.12f, 1.0f);
        //    glClear(GL_COLOR_BUFFER_BIT);

        //    ImGui::Render();

        //    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        //    SwapBuffers(hdc);
        //}

        MSG msg = {};

        while (GetMessage(&msg, nullptr, 0, 0) > 0) // получаем сообщние тз очереди винды
        {
            //&msg адрес структуры куда будет записано сообщение
            //nullptr получаем сообщения для всех окон потока
            //0 мини номер сообщения
            //0 макс номер сообщения
            TranslateMessage(&msg);
            DispatchMessage(&msg); // передаем в winproc

            ImGui_ImplOpenGL3_NewFrame(); // обновляем интерфейс
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            appInterface.draw();

            ImGui::Render(); // завершнение построения кадра

            glClear(GL_COLOR_BUFFER_BIT); // очистка цветового буффера
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData()); // отрисовка

            SwapBuffers(hdc); // двойная буферизация - рисуем в одном буфере, пока на экране отображается другое, потом меняемся
        }
    }
    // удаление фигни
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplWin32_Shutdown();

    ImGui::DestroyContext();
    // имгуй умирает
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(glContext);

    ReleaseDC(hwnd, hdc);
    DestroyWindow(hwnd);
    UnregisterClass(wc.lpszClassName, wc.hInstance);

    return 0;
}