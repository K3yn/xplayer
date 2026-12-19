#include "FileBrowser/FileBrowser.h"
#include "FileBrowser/BrowserView.h"

// Punto de entrada comun: la vista contiene el bucle y delega los datos de cada
// fuente (SD, SMB y USB) a su proveedor de directorios.
bool selectVideoFile(SDL_Renderer* renderer, PadState& pad, std::string& outPath) {
    if (!renderer)
        return false;

    BrowserView view(renderer, pad, outPath);
    return view.run();
}