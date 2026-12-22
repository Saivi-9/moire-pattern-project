#include <Gorgon/EntryPoint.h>
#include <Gorgon/UI.h>
#include <Gorgon/UI/Window.h>

#include "Application.h"

int Main(const std::vector<std::string> &args) {
    Gorgon::Initialize("MoireLab");

    Gorgon::UI::Window window({1280, 900}, "Moire Lab - Pattern Interference & Aliasing Visualiser");

    Gorgon::UI::Initialize();

    Application app(window);
    window.AllowResize();

    window.ClosingEvent.Register([&app](bool &allow) {
        allow = app.Quit();
    });

    window.DestroyedEvent.Register([&window]() {
        window.Quit();
    });

    window.Run();

    return 0;
}
