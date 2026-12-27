#pragma once

#include <string>
#include <vector>

#include "FileBrowser/FileBrowserItem.h"

// Proveedor común de directorios para LOCAL, SMB y USB.
// La UI del navegador Only trabaja con esta interfaz: cada fuente decide qué
// niveles tiene (archivos, dispositivos, servidores, recursos) y cómo entrar,
// retroceder o abrir un vídeo.
class DirectoryProvider {
public:
    enum class Level {
        Files,
        Devices,
        Servers,
        Shares
    };

    enum class EnterResult {
        Navigated,
        Selected,
        Handled,
        Failed
    };

    enum class BackResult {
        Navigated,
        FocusSources,
        Failed
    };

    virtual ~DirectoryProvider() = default;

    virtual Level level() const = 0;
    virtual const char* title() const = 0;
    virtual std::string subtitle() const = 0;
    virtual const char* help() const = 0;

    virtual bool isGrid() const { return false; }
    virtual bool truncateDuration() const { return false; }
    virtual const char* openMessage() const { return ""; }

    virtual bool refresh(std::vector<FileBrowserItem>& out, std::string& error) = 0;
    virtual void resolveDuration(FileBrowserItem&) {}
    virtual EnterResult enter(const FileBrowserItem& item,
                              std::vector<FileBrowserItem>& out,
                              std::string& error) = 0;
    virtual BackResult goBack(std::vector<FileBrowserItem>& out,
                              std::string& error) = 0;

    virtual void onEnter() {}
    virtual void onLeave() {}

    // Comprueba que la unidad de la vista actual siga conectada. Devuelve false
    // si el proveedor ha tenido que volver a un nivel superior.
    virtual bool checkConnection(std::vector<FileBrowserItem>& out,
                                 std::string& error) {
        (void)out;
        (void)error;
        return true;
    }

    // Guarda el vídeo elegido en la sesión y devuelve la ruta que usará mpv.
    virtual bool commitSelection(const FileBrowserItem& item,
                                 std::string& outPath,
                                 std::string& error) = 0;
    virtual bool playbackPath(const FileBrowserItem& item,
                              std::string& outPath) const = 0;

    // Reabre la carpeta/selección guardada al volver del reproductor.
    virtual bool restore(std::vector<FileBrowserItem>& out, std::string& error) = 0;
    virtual std::string restoredSelection() const { return std::string(); }

    // Clave del estado interno, para detectar cambios de carpeta/nivel.
    virtual std::string stateKey() const = 0;

    // Acciones específicas de la página de servidores SMB.
    virtual bool supportsServerActions() const { return false; }
    virtual bool isServerItem(int index) const { return false; }
    virtual bool isAddItem(const FileBrowserItem& item) const { return false; }
    virtual void addItem() {}
    virtual void editItem(int index) {}
    virtual void requestDelete(int index) {}
    virtual void cancelDelete() {}
    virtual bool hasPendingDelete() const { return false; }
    virtual std::string pendingDeleteName() const { return std::string(); }
    virtual bool confirmDelete() { return false; }

    virtual std::string actionError() const { return std::string(); }
    virtual void clearActionError() {}
};
