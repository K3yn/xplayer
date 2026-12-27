#pragma once

#include <string>
#include <vector>

#include "FileBrowser/DirectoryProvider.h"

// Carga los dispositivos conectados para mostrarlos como vista previa.
bool loadUsbDevicePreviewItems(std::vector<FileBrowserItem>& items,
                               std::string& error);

// Devuelve true si la ruta USB indicada sigue perteneciendo a una unidad montada.
// Acepta rutas devoptab como "ums0:/videos/pelicula.mp4".
bool isUsbPathConnected(const std::string& path);

// Avisa al navegador USB de que la unidad se ha desconectado durante la
// reproduccion, para mostrar el mensaje al volver a el.
void notifyUsbDriveDisconnected();

// Libera el servicio USB al cerrar la aplicación.
void shutdownUsbBrowser();

// Implementación del proveedor común para memorias USB.
// Maneja la página de dispositivos y la navegación de carpetas dentro de cada
// unidad con las mismas reglas que el navegador local.
class UsbDirectoryProvider : public DirectoryProvider {
public:
    UsbDirectoryProvider();

    Level level() const override { return level_; }
    const char* title() const override { return "USB STORAGE"; }
    std::string subtitle() const override;
    const char* help() const override;

    bool refresh(std::vector<FileBrowserItem>& out, std::string& error) override;
    EnterResult enter(const FileBrowserItem& item,
                      std::vector<FileBrowserItem>& out,
                      std::string& error) override;
    BackResult goBack(std::vector<FileBrowserItem>& out,
                      std::string& error) override;

    void onEnter() override;

    bool checkConnection(std::vector<FileBrowserItem>& out,
                         std::string& error) override;

    bool commitSelection(const FileBrowserItem& item,
                         std::string& outPath,
                         std::string& error) override;
    bool playbackPath(const FileBrowserItem& item,
                      std::string& outPath) const override;
    bool restore(std::vector<FileBrowserItem>& out, std::string& error) override;
    std::string restoredSelection() const override { return restoredSelection_; }
    std::string stateKey() const override {
        return std::to_string(static_cast<int>(level_)) + ":" + currentPath_;
    }

    void resolveDuration(FileBrowserItem& item) override;

private:
    bool openDevice(const std::string& mountName,
                    std::vector<FileBrowserItem>& out,
                    std::string& error);

    Level level_ = Level::Devices;
    std::vector<std::string> mounts_;
    std::string currentMount_;
    std::string rootPath_;
    std::string currentPath_;
    std::string notice_;
    std::string restoredSelection_;
};