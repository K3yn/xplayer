
#pragma once

#include <ctime>
#include <cstdint>
#include <string>
#include <vector>

#include <smb2/smb2.h>
#include <smb2/libsmb2.h>
#include <smb2/libsmb2-raw.h>
#include <smb2/libsmb2-share-enum.h>

void setSambaNetworkReady(bool ready);

// ============================================================
// CONFIGURACION DE UN SERVIDOR
// ============================================================
// Datos permanentes guardados en servers.cfg.
// No contiene ningun recurso compartido.

struct SambaServerConfig {
    std::string name;
    std::string host;
    std::string username;
    std::string password;
    std::string domain;
};

// ============================================================
// RECURSO COMPARTIDO
// ============================================================

struct SambaShareInfo {
    std::string name;
    std::string remark;
    uint32_t type;
};

// ============================================================
// SERVIDOR ACTIVO
// ============================================================
// Incluye el recurso compartido de la conexion actual.
// No se guarda en servers.cfg.

struct SambaActiveServer {
    std::string name;
    std::string host;
    std::string username;
    std::string domain;
    std::string share;
};

// ============================================================
// SAMBA CONNECTION
// ============================================================

class SambaConnection {
public:

    SambaConnection();
    ~SambaConnection();

    SambaConnection(const SambaConnection&) = delete;
    SambaConnection& operator=(const SambaConnection&) = delete;

    // --------------------------------------------------------
    // CONFIGURACION DE SERVIDORES
    // --------------------------------------------------------

    bool loadServers(std::string& error);

    bool saveServers(std::string& error) const;

    bool addServer(
        const SambaServerConfig& server,
        std::string& error
    );

    bool updateServer(
        size_t index,
        const SambaServerConfig& server,
        std::string& error
    );

    bool removeServer(
        size_t index,
        std::string& error
    );

    const std::vector<SambaServerConfig>& getServers() const;

    // --------------------------------------------------------
    // CONEXION A SERVIDORES
    // --------------------------------------------------------

    // A NAS may be listed several times with different accounts.
    size_t findServer(const std::string& name, const std::string& host) const;

    bool connectServer(
        size_t index,
        std::string& error
    );

    bool connectTemporaryServer(
        const SambaServerConfig& server,
        std::string& error
    );

    // --------------------------------------------------------
    // ENUMERACION DE RECURSOS COMPARTIDOS
    // --------------------------------------------------------

    bool enumerateShares(
        std::vector<SambaShareInfo>& shares,
        std::string& error
    );

    // --------------------------------------------------------
    // CONEXION A UN RECURSO COMPARTIDO
    // --------------------------------------------------------

    bool connectShare(
        const std::string& share,
        std::string& error
    );

    // --------------------------------------------------------
    // ESTADO Y DESCONEXION
    // --------------------------------------------------------

    void disconnect();

    bool isConnected() const;

    struct smb2_context* getContext() const;

    const SambaActiveServer* getActiveServer() const;

    // Crea una conexion independiente para reproducir un archivo sin compartir
    // el contexto usado por el navegador.
    struct smb2_context* createPlaybackContext(std::string& error) const;

private:

    // --------------------------------------------------------
    // DATOS INTERNOS
    // --------------------------------------------------------

    std::vector<SambaServerConfig> servers;

    struct smb2_context* context;

    SambaServerConfig activeCredentials;

    SambaActiveServer activeServer;

    bool connected;

    // --------------------------------------------------------
    // FUNCIONES INTERNAS
    // --------------------------------------------------------

    static bool validateServer(
        const SambaServerConfig& server,
        std::string& error
    );

    static struct smb2_context* createConnectedContext(
        const SambaServerConfig& server,
        const std::string& share,
        std::string& error
    );

    void destroyContext(
        struct smb2_context* smbContext
    );
};
