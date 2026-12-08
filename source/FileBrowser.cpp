
#include "FileBrowser.h"
#include "UIFonts.h"
#include "DebugMsgs.h"
#include "RomfsIO.h"

#include <dirent.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <sys/stat.h>
#include <cerrno>
#include <cstring>
#include <map>

extern "C" {
#include <libavformat/avformat.h>
}

// Convierte el tamaño del archivo a una cadena legible.
static std::string formatFileSize(uint64_t bytes) {
    char buffer[32];
    const double size = static_cast<double>(bytes);

    if (bytes >= 1024ULL * 1024ULL * 1024ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.2f GB", size / (1024.0 * 1024.0 * 1024.0));
    } else if (bytes >= 1024ULL * 1024ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.1f MB", size / (1024.0 * 1024.0));
    } else if (bytes >= 1024ULL) {
        std::snprintf(buffer, sizeof(buffer), "%.1f KB", size / 1024.0);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%llu B", static_cast<unsigned long long>(bytes));
    }

    return buffer;
}

// Lee la duración de los vídeos con FFmpeg de forma optimizada.
static std::string getVideoDuration(const std::string& path) {
    FILE* file = std::fopen(path.c_str(), "rb");
    if (!file) {
        return "--:--";
    }

    AVFormatContext* format = avformat_alloc_context();
    if (!format) {
        std::fclose(file);
        return "--:--";
    }

    const int ioBufferSize = 32768;
    uint8_t* ioBuffer = static_cast<uint8_t*>(av_malloc(ioBufferSize));
    if (!ioBuffer) {
        avformat_free_context(format);
        std::fclose(file);
        return "--:--";
    }

    AVIOContext* io = avio_alloc_context(
        ioBuffer,
        ioBufferSize,
        0,
        file,
        readRomfs,
        nullptr,
        seekRomfs
    );

    if (!io) {
        av_free(ioBuffer);
        avformat_free_context(format);
        std::fclose(file);
        return "--:--";
    }

    format->pb = io;
    format->flags |= AVFMT_FLAG_CUSTOM_IO;

    AVDictionary* options = nullptr;
    av_dict_set(&options, "analyzeduration", "2000000", 0);
    av_dict_set(&options, "probesize", "500000", 0);

    const int openRet = avformat_open_input(&format, nullptr, nullptr, &options);
    av_dict_free(&options);

    int infoRet = openRet;
    if (openRet >= 0 && format) {
        infoRet = avformat_find_stream_info(format, nullptr);
    }

    int64_t durationUs = AV_NOPTS_VALUE;
    if (infoRet >= 0 && format) {
        if (format->duration != AV_NOPTS_VALUE && format->duration > 0) {
            durationUs = format->duration;
        } else {
            for (unsigned int i = 0; i < format->nb_streams; ++i) {
                AVStream* stream = format->streams[i];
                if (stream && stream->duration != AV_NOPTS_VALUE && stream->duration > 0) {
                    const int64_t streamDurationUs = av_rescale_q(
                        stream->duration,
                        stream->time_base,
                        AVRational{1, AV_TIME_BASE}
                    );
                    if (streamDurationUs > 0 && (durationUs == AV_NOPTS_VALUE || streamDurationUs > durationUs)) {
                        durationUs = streamDurationUs;
                    }
                }
            }
        }
    }

    if (format)
        avformat_close_input(&format);

    avio_context_free(&io);
    std::fclose(file);

    if (durationUs == AV_NOPTS_VALUE || durationUs <= 0)
        return "--:--";

    const int64_t totalSeconds = durationUs / AV_TIME_BASE;
    const int hours = static_cast<int>(totalSeconds / 3600);
    const int minutes = static_cast<int>((totalSeconds % 3600) / 60);
    const int seconds = static_cast<int>(totalSeconds % 60);

    char buffer[32];
    if (hours > 0)
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d", hours, minutes, seconds);
    else
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d", minutes, seconds);

    return buffer;
}

// Acorta nombres largos de ficheros.
static std::string shortenFileName(const std::string& name, size_t maxChars) {
    if (name.length() <= maxChars) {
        return name;
    }
    if (maxChars <= 3) {
        return name.substr(0, maxChars);
    }
    return name.substr(0, maxChars - 3) + "...";
}

// Dibuja un icono sencillo de carpeta para los directorios.
static void drawFolderIcon(SDL_Renderer* renderer, int x, int y) {
    if (!renderer)
        return;

    // Pestaña superior.
    SDL_SetRenderDrawColor(renderer, 115, 190, 250, 255);
    SDL_Rect tab = { x + 3, y + 1, 14, 8 };
    SDL_RenderFillRect(renderer, &tab);

    // Cuerpo de la carpeta.
    SDL_SetRenderDrawColor(renderer, 55, 145, 225, 255);
    SDL_Rect body = { x, y + 7, 29, 18 };
    SDL_RenderFillRect(renderer, &body);

    // Borde claro para que destaque sobre el fondo.
    SDL_SetRenderDrawColor(renderer, 155, 215, 255, 255);
    SDL_RenderDrawRect(renderer, &body);
}

struct BrowserItem {
    std::string name;
    std::string fullPath;
    std::string sizeStr;
    std::string durationStr;
    bool isDirectory;
    bool isParentLink;
};

// Función auxiliar para subir un nivel en la ruta.
static std::string getParentPath(const std::string& path) {
    std::string p = path;
    if (!p.empty() && p.back() == '/') {
        p.pop_back();
    }
    size_t lastSlash = p.find_last_of('/');
    if (lastSlash == std::string::npos || lastSlash < 4) {
        return "sdmc:/";
    }
    return p.substr(0, lastSlash + 1);
}

bool selectVideoFile(SDL_Renderer* renderer, PadState& pad, std::string& outPath) {
    static std::string savedPath = "";

    std::string rootPath = savedPath;
    if (rootPath.empty()) {
        rootPath = "sdmc:/media";
    }

    if (rootPath.length() > 6 && rootPath.back() == '/') {
        rootPath.pop_back();
    }

    DIR* testDir = opendir(rootPath.c_str());
    if (!testDir) {
        rootPath = "sdmc:/media";
        DIR* testDir2 = opendir(rootPath.c_str());
        if (!testDir2) {
            rootPath = "sdmc:/";
        } else {
            closedir(testDir2);
        }
    } else {
        closedir(testDir);
    }

    std::string currentPath = rootPath;
    std::string lastPath = "";
    int selectedIndex = 0;
    int scrollOffset = 0;
    const int maxVisible = 7;

    int renderW = 1280;
    int renderH = 720;

    const int listStartY = 190;
    const int itemHeight = 60;
    const int btnX = 80;
    const int btnWidth = 1120;

    std::string debugMessage = "Browser ready";
    std::map<std::string, std::string> durationCache;

    padUpdate(&pad);
    while ((padGetButtons(&pad) & (HidNpadButton_A | HidNpadButton_B | HidNpadButton_Plus)) && appletMainLoop()) {
        padUpdate(&pad);
        SDL_Delay(16);
    }

    padUpdate(&pad);
    u64 previousButtons = padGetButtons(&pad);

    Uint32 touchDownTime = 0;
    float touchStartX = 0.0f;
    float touchStartY = 0.0f;
    int scrollOffsetAtTouch = 0;
    bool isTrackingTouch = false;

    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);

    while (appletMainLoop()) {
        bool pathChanged = (currentPath != lastPath);
        lastPath = currentPath;

        std::vector<BrowserItem> items;

        if (currentPath != "sdmc:/") {
            items.push_back({"..", getParentPath(currentPath), "<DIR>", "", true, true});
        }

        DIR* dir = opendir(currentPath.c_str());
        if (dir) {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr) {
                std::string name(entry->d_name);
                if (name == "." || name == "..") continue;

                std::string fullPath = currentPath;
                if (!fullPath.empty() && fullPath.back() != '/') fullPath += "/";
                fullPath += name;

                struct stat fileInfo;
                if (stat(fullPath.c_str(), &fileInfo) == 0) {
                    if (S_ISDIR(fileInfo.st_mode)) {
                        items.push_back({name, fullPath, "<DIR>", "", true, false});
                    } else {
                        if (name.length() > 4) {
                            std::string ext = name.substr(name.length() - 4);
                            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });

                            if (ext == ".mp4" || ext == ".mkv" || ext == ".avi" || ext == ".mov") {
                                uint64_t fileSize = static_cast<uint64_t>(fileInfo.st_size);
                                std::string sizeStr = formatFileSize(fileSize);

                                std::string durationStr = "--:--";
                                if (durationCache.find(fullPath) != durationCache.end()) {
                                    durationStr = durationCache[fullPath];
                                } else {
                                    durationStr = getVideoDuration(fullPath);
                                    durationCache[fullPath] = durationStr;
                                }

                                items.push_back({name, fullPath, sizeStr, durationStr, false, false});
                            }
                        }
                    }
                }
            }
            closedir(dir);
        }

        std::sort(items.begin(), items.end(), [](const BrowserItem& a, const BrowserItem& b) {
            if (a.isParentLink != b.isParentLink) {
                return a.isParentLink > b.isParentLink;
            }
            if (a.isDirectory != b.isDirectory) {
                return a.isDirectory > b.isDirectory;
            }
            return a.name < b.name;
        });

        // Si cambiamos de directorio, seleccionamos el primer archivo real (índice 1 si hay '..').
        if (pathChanged) {
            selectedIndex = (items.size() > 1 && items[0].isParentLink) ? 1 : 0;
            scrollOffset = 0;
        }

        if (items.empty()) {
            selectedIndex = 0;
            scrollOffset = 0;
        } else {
            if (selectedIndex >= (int)items.size()) {
                selectedIndex = (int)items.size() - 1;
            }
            if (selectedIndex < 0) {
                selectedIndex = 0;
            }
            if (selectedIndex < scrollOffset) {
                scrollOffset = selectedIndex;
            } else if (selectedIndex >= scrollOffset + maxVisible) {
                scrollOffset = selectedIndex - maxVisible + 1;
            }
        }

        // --- LECTURA DEL MANDO ---
        padUpdate(&pad);
        u64 buttons = padGetButtons(&pad);
        u64 buttonsDown = buttons & ~previousButtons;
        previousButtons = buttons;

        if (buttonsDown & HidNpadButton_A) {
            if (!items.empty()) {
                const BrowserItem& selected = items[selectedIndex];
                if (selected.isDirectory) {
                    currentPath = selected.fullPath;
                    debugMessage = "Entering: " + selected.name;
                } else {
                    savedPath = currentPath;
                    outPath = selected.fullPath;
                    debugMessage = "OPENING (A): " + outPath;

                    SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
                    SDL_RenderClear(renderer);

                    drawDebugStatusMessage(
                        renderer,
                        debugMessage,
                        {80, 255, 80, 255}
                    );

                    SDL_RenderPresent(renderer);
                    SDL_Delay(400);

                    return true;
                }
            }
        }

        // Botón B: Vuelve directamente al menú principal desde cualquier sitio.
        if (buttonsDown & HidNpadButton_B) {
            savedPath.clear();
            debugMessage = "RETURNING TO THE MAIN MENU";
            return false;
        }

        if ((buttonsDown & HidNpadButton_Plus)) {
            savedPath.clear();
            debugMessage = "EXITING TO MENU";
            return false;
        }

        if ((buttonsDown & HidNpadButton_Down) || (buttonsDown & HidNpadButton_StickLDown)) {
            if (!items.empty()) {
                selectedIndex = (selectedIndex + 1) % (int)items.size();
                if (selectedIndex < scrollOffset) {
                    scrollOffset = selectedIndex;
                } else if (selectedIndex >= scrollOffset + maxVisible) {
                    scrollOffset = selectedIndex - maxVisible + 1;
                }
            }
        }

        if ((buttonsDown & HidNpadButton_Up) || (buttonsDown & HidNpadButton_StickLUp)) {
            if (!items.empty()) {
                selectedIndex = (selectedIndex - 1 + (int)items.size()) % (int)items.size();
                if (selectedIndex < scrollOffset) {
                    scrollOffset = selectedIndex;
                } else if (selectedIndex >= scrollOffset + maxVisible) {
                    scrollOffset = selectedIndex - maxVisible + 1;
                }
            }
        }

        if (buttonsDown & HidNpadButton_R) {
            if (!items.empty()) {
                selectedIndex = std::min((int)items.size() - 1, selectedIndex + maxVisible);
                if (selectedIndex >= scrollOffset + maxVisible) {
                    scrollOffset = selectedIndex - maxVisible + 1;
                }
            }
        }

        if (buttonsDown & HidNpadButton_L) {
            selectedIndex = std::max(0, selectedIndex - maxVisible);
            if (selectedIndex < scrollOffset) {
                scrollOffset = selectedIndex;
            }
        }

        // --- GESTIÓN TÁCTIL ---
        SDL_Event event;

        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                savedPath.clear();
                return false;
            }

            if (event.type == SDL_FINGERDOWN || event.type == SDL_MOUSEBUTTONDOWN) {
                SDL_GetRendererOutputSize(renderer, &renderW, &renderH);

                if (event.type == SDL_FINGERDOWN) {
                    touchStartX = event.tfinger.x * 1280.0f;
                    touchStartY = event.tfinger.y * 720.0f;
                } else {
                    touchStartX = (float)event.button.x * (1280.0f / (float)renderW);
                    touchStartY = (float)event.button.y * (720.0f / (float)renderH);
                }

                touchDownTime = SDL_GetTicks();
                scrollOffsetAtTouch = scrollOffset;
                isTrackingTouch = true;
            }
            else if (event.type == SDL_FINGERMOTION || event.type == SDL_MOUSEMOTION) {
                if (isTrackingTouch) {
                    float currentY = 0.0f;

                    if (event.type == SDL_FINGERMOTION) {
                        currentY = event.tfinger.y * 720.0f;
                    } else {
                        currentY = (float)event.button.y * (720.0f / (float)renderH);
                    }

                    if (SDL_GetTicks() - touchDownTime >= 250) {
                        float deltaY = currentY - touchStartY;
                        int deltaItems = (int)(-deltaY / (float)itemHeight);

                        int newOffset = scrollOffsetAtTouch + deltaItems;
                        int maxScroll = std::max(0, (int)items.size() - maxVisible);

                        if (newOffset < 0) newOffset = 0;
                        if (newOffset > maxScroll) newOffset = maxScroll;

                        if (newOffset != scrollOffset) {
                            scrollOffset = newOffset;
                        }
                    }
                }
            }
            else if (event.type == SDL_FINGERUP || event.type == SDL_MOUSEBUTTONUP) {
                if (isTrackingTouch) {
                    Uint32 elapsed = SDL_GetTicks() - touchDownTime;

                    if (elapsed < 250) {
                        for (int i = 0; i < maxVisible; i++) {
                            int fileIdx = scrollOffset + i;
                            if (fileIdx >= (int)items.size()) break;

                            int currentY = listStartY + i * itemHeight;

                            if (touchStartX >= btnX && touchStartX <= btnX + btnWidth &&
                                touchStartY >= currentY && touchStartY <= currentY + itemHeight - 6) {

                                if (fileIdx == selectedIndex) {
                                    const BrowserItem& selected = items[selectedIndex];

                                    if (selected.isDirectory) {
                                        currentPath = selected.fullPath;
                                    } else {
                                        savedPath = currentPath;
                                        outPath = selected.fullPath;
                                        debugMessage = "OPENING: " + outPath;

                                        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
                                        SDL_RenderClear(renderer);

                                        drawDebugStatusMessage(
                                            renderer,
                                            debugMessage,
                                            {80, 255, 80, 255}
                                        );

                                        SDL_RenderPresent(renderer);
                                        SDL_Delay(400);

                                        return true;
                                    }
                                } else {
                                    selectedIndex = fileIdx;
                                }

                                break;
                            }
                        }
                    }

                    isTrackingTouch = false;
                }
            }
        }

        // =====================================
        // DIBUJAR NAVEGADOR
        // =====================================
        SDL_SetRenderDrawColor(renderer, 15, 20, 32, 255);
        SDL_RenderClear(renderer);

        drawUIText(renderer, "BROWSE FOLDERS", 80, 50, 48, {90, 190, 255, 255}, true);
        drawUIText(renderer, ("Path " + currentPath).c_str(), 80, 108, 24, {150, 160, 180, 255}, false);
        drawUIText(renderer, "A: Enter/Open | B: Return to Menu | Drag: Scroll", 410, 112, 20, {150, 160, 180, 255}, false);

        drawUIText(renderer, "NAME", 105, 155, 21, {90, 190, 255, 255}, true);

        // Cabeceras de SIZE y DURATION alineadas a la derecha.
        drawUIText(renderer, "SIZE", 920 - 40, 155, 21, {90, 190, 255, 255}, true);
        drawUIText(renderer, "DURATION", 1180 - 95, 155, 21, {90, 190, 255, 255}, true);

        for (int i = 0; i < maxVisible; i++) {
            int fileIdx = scrollOffset + i;
            if (fileIdx >= (int)items.size()) break;

            int currentY = listStartY + i * itemHeight;

            SDL_Rect itemRect = {
                btnX,
                currentY,
                btnWidth,
                itemHeight - 6
            };

            if (fileIdx == selectedIndex) {
                SDL_SetRenderDrawColor(renderer, 40, 110, 200, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 30, 40, 60, 255);
            }

            SDL_RenderFillRect(renderer, &itemRect);

            SDL_Color textColor = (fileIdx == selectedIndex)
                ? SDL_Color{80, 255, 120, 255}
                : SDL_Color{255, 255, 255, 255};

            const std::string prefix = "  ";
            std::string displayName;

            if (items[fileIdx].isParentLink) {
                displayName = prefix + ".. Level Up";
            } else if (items[fileIdx].isDirectory) {
                displayName = prefix + items[fileIdx].name;
            } else {
                displayName = prefix + shortenFileName(items[fileIdx].name, 43);
            }

            // Los directorios muestran el icono a la izquierda; los vídeos mantienen su posición.
            int nameX = 105;

            if (items[fileIdx].isDirectory) {
                drawFolderIcon(renderer, 105, currentY + 17);
                nameX = 145;
            }

            drawUIText(
                renderer,
                displayName.c_str(),
                nameX,
                currentY + 15,
                24,
                textColor,
                false
            );

            // Cálculo para alinear SIZE a la derecha (borde derecho en X = 920).
            const std::string& sizeText = items[fileIdx].sizeStr;
            int sizeTextWidth = 0;

            for (char c : sizeText) {
                sizeTextWidth += (c == '.' || c == ' ') ? 7 : 13;
            }

            const int sizeRightEdge = 920;
            const int sizeTextX = sizeRightEdge - sizeTextWidth;

            drawUIText(
                renderer,
                sizeText.c_str(),
                sizeTextX,
                currentY + 15,
                24,
                textColor,
                false
            );

            // Cálculo para alinear DURATION a la derecha (borde derecho en X = 1180).
            const std::string& durationText = items[fileIdx].durationStr;
            int durationTextWidth = 0;

            for (char c : durationText) {
                durationTextWidth += (c == ':') ? 7 : 13;
            }

            const int durationRightEdge = 1180;
            const int durationTextX = durationRightEdge - durationTextWidth;

            drawUIText(
                renderer,
                durationText.c_str(),
                durationTextX,
                currentY + 15,
                24,
                textColor,
                false
            );
        }

        // Mensajes de depuración centralizados en DebugOverlay.cpp.
        drawFileBrowserDebug(
            renderer,
            debugMessage,
            selectedIndex,
            static_cast<int>(items.size())
        );

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    return false;
}
