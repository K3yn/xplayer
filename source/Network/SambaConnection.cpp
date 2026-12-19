
#include "Network/SambaConnection.h"
#include "Network/SambaConfig.h"

#include <smb2/libsmb2-share-enum.h>

#include <cstdio>
#include <cstring>
#include <cerrno>
#include <algorithm>
#include <cstdint>

#include <sys/stat.h>
#include <unistd.h>

namespace {
bool networkReady = false;

// ============================================================
// CONFIGURACION
// ============================================================

static const char* CONFIG_DIRECTORY =
    "sdmc:/switch/xplayer/configuration";

static const char* LEGACY_CONFIG_DIRECTORY =
    "sdmc:/switch/xplayer/network";

static const char* CONFIG_FILE =
    "sdmc:/switch/xplayer/configuration/servers.cfg";

static const char* TEMP_CONFIG_FILE =
    "sdmc:/switch/xplayer/configuration/servers.cfg.tmp";

static const char* BACKUP_CONFIG_FILE =
    "sdmc:/switch/xplayer/configuration/servers.cfg.bak";

static const char* LEGACY_CONFIG_FILE =
    "sdmc:/switch/xplayer/network/servers.cfg";

static const char* CONFIG_HEADER =
    "XPLAYER_SMB_SERVERS_V2";

// Version anterior: guardaba tambien el recurso compartido.
// Se sigue leyendo para no perder los perfiles ya creados.
static const char* LEGACY_CONFIG_HEADER =
    "XPLAYER_SMB_SERVERS_V1";

// ============================================================
// DIRECTORIOS
// ============================================================

static bool createDirectory(const char* path) {
    if (mkdir(path, 0777) == 0) {
        return true;
    }

    return errno == EEXIST;
}

static bool ensureConfigDirectory(std::string& error) {
    if (!createDirectory("sdmc:/switch")) {
        error = "Cannot create /switch directory";
        return false;
    }

    if (!createDirectory("sdmc:/switch/xplayer")) {
        error = "Cannot create XPLAYER directory";
        return false;
    }

    // Migra la carpeta antigua completa cuando la nueva aún no existe.
    struct stat configInfo = {};
    struct stat legacyInfo = {};
    const bool configExists = stat(CONFIG_DIRECTORY, &configInfo) == 0;
    const bool legacyExists = stat(LEGACY_CONFIG_DIRECTORY, &legacyInfo) == 0;
    if (!configExists && legacyExists &&
        std::rename(LEGACY_CONFIG_DIRECTORY, CONFIG_DIRECTORY) == 0) {
        return true;
    }

    if (!createDirectory(CONFIG_DIRECTORY)) {
        error = "Cannot create configuration directory";
        return false;
    }

    // Si ambas carpetas existen, conserva los servidores antiguos cuando
    // todavía no hay un archivo nuevo.
    struct stat status{};
    const bool currentExists = stat(CONFIG_FILE, &status) == 0;
    if (!currentExists) {
        if (errno != ENOENT) {
            error = "Cannot check SMB configuration";
            return false;
        }
        // Never migrate an older file over an interrupted save.
        if (stat(BACKUP_CONFIG_FILE, &status) == 0)
            return true;
        if (errno != ENOENT) {
            error = "Cannot check SMB backup";
            return false;
        }
    }

    bool legacyServerMigrated = false;
    if (!currentExists) {
        FILE* legacyFile = std::fopen(LEGACY_CONFIG_FILE, "rb");
        if (legacyFile) {
            std::fclose(legacyFile);
            if (std::rename(LEGACY_CONFIG_FILE, CONFIG_FILE) == 0) {
                legacyServerMigrated = true;
            } else {
                FILE* source = std::fopen(LEGACY_CONFIG_FILE, "rb");
                FILE* destination = std::fopen(CONFIG_FILE, "wb");
                bool copied = source && destination;
                char buffer[4096];
                size_t bytesRead = 0;
                while (copied &&
                       (bytesRead = std::fread(buffer, 1, sizeof(buffer), source)) > 0) {
                    if (std::fwrite(buffer, 1, bytesRead, destination) != bytesRead)
                        copied = false;
                }
                if (source && std::ferror(source))
                    copied = false;
                if (source)
                    std::fclose(source);
                if (destination && std::fclose(destination) != 0)
                    copied = false;
                if (!copied) {
                    std::remove(CONFIG_FILE);
                    error = "Cannot migrate existing SMB configuration";
                    return false;
                }
                std::remove(LEGACY_CONFIG_FILE);
                legacyServerMigrated = true;
            }
        }
    }

    // La carpeta antigua desaparece si ya no contiene archivos pendientes.
    if (legacyServerMigrated)
        rmdir(LEGACY_CONFIG_DIRECTORY);

    return true;
}

// ============================================================
// CODIFICACION HEXADECIMAL
// ============================================================

static std::string encodeHex(const std::string& input) {
    static const char hex[] = "0123456789ABCDEF";

    std::string output;
    output.reserve(input.size() * 2);

    for (unsigned char c : input) {
        output.push_back(hex[(c >> 4) & 0x0F]);
        output.push_back(hex[c & 0x0F]);
    }

    return output;
}

static int hexValue(char c) {
    if (c >= '0' && c <= '9')
        return c - '0';

    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;

    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;

    return -1;
}

static bool decodeHex(
    const std::string& input,
    std::string& output
) {
    output.clear();

    if (input.size() % 2 != 0) {
        return false;
    }

    output.reserve(input.size() / 2);

    for (size_t i = 0; i < input.size(); i += 2) {
        const int high = hexValue(input[i]);
        const int low = hexValue(input[i + 1]);

        if (high < 0 || low < 0) {
            output.clear();
            return false;
        }

        output.push_back(
            static_cast<char>((high << 4) | low)
        );
    }

    return true;
}

// ============================================================
// SEPARACION DE CAMPOS
// ============================================================

static bool splitFields(
    const std::string& line,
    size_t expectedFields,
    std::vector<std::string>& fields
) {
    fields.clear();

    size_t start = 0;

    while (true) {
        const size_t position = line.find('\t', start);

        if (position == std::string::npos) {
            fields.push_back(line.substr(start));
            break;
        }

        fields.push_back(
            line.substr(start, position - start)
        );

        start = position + 1;
    }

    return fields.size() == expectedFields;
}

// ============================================================
// CODIFICACION DE SERVIDOR
// ============================================================

static std::string encodeServer(
    const SambaServerConfig& server
) {
    return encodeHex(server.name) + "\t" +
           encodeHex(server.host) + "\t" +
           encodeHex(server.username) + "\t" +
           encodeHex(server.password) + "\t" +
           encodeHex(server.domain);
}

static bool decodeServer(
    const std::string& line,
    SambaServerConfig& server,
    bool legacyFormat
) {
    std::vector<std::string> fields;

    if (legacyFormat) {
        // name, host, share, username, password, domain
        if (!splitFields(line, 6, fields))
            return false;

        return decodeHex(fields[0], server.name) &&
               decodeHex(fields[1], server.host) &&
               decodeHex(fields[3], server.username) &&
               decodeHex(fields[4], server.password) &&
               decodeHex(fields[5], server.domain);
    }

    // name, host, username, password, domain
    if (!splitFields(line, 5, fields))
        return false;

    return decodeHex(fields[0], server.name) &&
           decodeHex(fields[1], server.host) &&
           decodeHex(fields[2], server.username) &&
           decodeHex(fields[3], server.password) &&
           decodeHex(fields[4], server.domain);
}

// ============================================================
// FILTRADO DE RECURSOS COMPARTIDOS
// ============================================================

static bool isVisibleDiskShare(
    const smb2_share_info_1& share
) {
    if (!share.netname || !share.netname[0]) {
        return false;
    }

    // Solo recursos compartidos de tipo DISKTREE.
    if ((share.type & 0xFF) != SMB2_SHARE_TYPE_DISKTREE) {
        return false;
    }

    // Excluir recursos ocultos.
    if (share.type & SMB2_SHARE_TYPE_HIDDEN) {
        return false;
    }

    const std::string name = share.netname;

    // Excluir recursos administrativos terminados en $.
    if (!name.empty() && name.back() == '$') {
        return false;
    }

    return true;
}

} // namespace

void setSambaNetworkReady(bool ready) {
    networkReady = ready;
}

// ============================================================
// CONSTRUCTOR / DESTRUCTOR
// ============================================================

SambaConnection::SambaConnection()
    : context(nullptr),
      connected(false) {
}

SambaConnection::~SambaConnection() {
    disconnect();
}

// ============================================================
// VALIDACION
// ============================================================

bool SambaConnection::validateServer(
    const SambaServerConfig& server,
    std::string& error
) {
    if (server.name.empty()) {
        error = "Server name cannot be empty";
        return false;
    }

    if (server.host.empty()) {
        error = "Server address cannot be empty";
        return false;
    }

    if (server.name.find('\0') != std::string::npos ||
        server.host.find('\0') != std::string::npos ||
        server.username.find('\0') != std::string::npos ||
        server.password.find('\0') != std::string::npos ||
        server.domain.find('\0') != std::string::npos) {
        error = "Invalid server configuration";
        return false;
    }

    return true;
}

// ============================================================
// CARGAR SERVIDORES
// ============================================================

bool SambaConnection::loadServers(std::string& error) {
    error.clear();

    if (!ensureConfigDirectory(error))
        return false;

    FILE* file = std::fopen(CONFIG_FILE, "rb");
    const bool recoverBackup = !file && errno == ENOENT;
    if (recoverBackup)
        file = std::fopen(BACKUP_CONFIG_FILE, "rb");

    if (!file) {
        if (errno == ENOENT) {
            servers.clear();
            return true;
        }

        error = "Cannot open SMB configuration file";
        return false;
    }

    char header[128] = {};

    if (!std::fgets(header, sizeof(header), file)) {
        std::fclose(file);
        error = "Invalid SMB configuration file";
        return false;
    }

    size_t headerLength = std::strlen(header);

    while (headerLength > 0 &&
           (header[headerLength - 1] == '\n' ||
            header[headerLength - 1] == '\r')) {
        header[--headerLength] = '\0';
    }

    bool legacyFormat = false;

    if (std::strcmp(header, CONFIG_HEADER) == 0) {
        legacyFormat = false;
    } else if (std::strcmp(header, LEGACY_CONFIG_HEADER) == 0) {
        legacyFormat = true;
    } else {
        std::fclose(file);
        error = "Unsupported SMB configuration version";
        return false;
    }

    std::vector<SambaServerConfig> loadedServers;

    char line[8192];

    while (std::fgets(line, sizeof(line), file)) {
        size_t length = std::strlen(line);

        while (length > 0 &&
               (line[length - 1] == '\n' ||
                line[length - 1] == '\r')) {
            line[--length] = '\0';
        }

        if (length == 0) {
            continue;
        }

        SambaServerConfig server;

        if (!decodeServer(line, server, legacyFormat)) {
            std::fclose(file);
            error = "Invalid entry in SMB configuration";
            return false;
        }

        std::string validationError;

        if (!validateServer(server, validationError)) {
            std::fclose(file);
            error = "Invalid server entry in SMB configuration";
            return false;
        }

        loadedServers.push_back(server);
    }

    const bool readError = std::ferror(file) != 0;

    std::fclose(file);

    if (readError) {
        error = "Error reading SMB configuration";
        return false;
    }

    if (recoverBackup && std::rename(BACKUP_CONFIG_FILE, CONFIG_FILE) != 0) {
        error = "Cannot restore SMB configuration";
        return false;
    }
    servers.swap(loadedServers);

    return true;
}

// ============================================================
// GUARDAR SERVIDORES
// ============================================================

bool SambaConnection::saveServers(std::string& error) const {
    error.clear();

    if (!ensureConfigDirectory(error)) {
        return false;
    }

    FILE* file = std::fopen(TEMP_CONFIG_FILE, "wb");

    if (!file) {
        error = "Cannot create temporary SMB configuration";
        return false;
    }

    bool success = true;

    if (std::fprintf(file, "%s\n", CONFIG_HEADER) < 0) {
        success = false;
    }

    for (const auto& server : servers) {
        if (!success) {
            break;
        }

        const std::string encoded = encodeServer(server);

        if (std::fprintf(file, "%s\n", encoded.c_str()) < 0) {
            success = false;
        }
    }

    if (std::fflush(file) != 0) {
        success = false;
    }

    if (std::fclose(file) != 0) {
        success = false;
    }

    if (!success) {
        std::remove(TEMP_CONFIG_FILE);
        error = "Error writing SMB configuration";
        return false;
    }

    struct stat status{};
    if (stat(CONFIG_FILE, &status) == 0) {
        if (std::remove(BACKUP_CONFIG_FILE) != 0 && errno != ENOENT) {
            error = "Cannot rotate SMB backup";
            return false;
        }
    } else {
        if (errno != ENOENT) {
            error = "Cannot check SMB configuration";
            return false;
        }
        if (stat(BACKUP_CONFIG_FILE, &status) == 0 || errno != ENOENT) {
            error = "Reload SMB configuration before saving";
            return false;
        }
    }

    bool hadOriginal = false;

    if (std::rename(CONFIG_FILE, BACKUP_CONFIG_FILE) == 0) {
        hadOriginal = true;
    } else if (errno != ENOENT) {
        std::remove(TEMP_CONFIG_FILE);
        error = "Cannot backup existing SMB configuration";
        return false;
    }

    if (std::rename(TEMP_CONFIG_FILE, CONFIG_FILE) != 0) {
        if (hadOriginal) {
            std::rename(BACKUP_CONFIG_FILE, CONFIG_FILE);
        }

        std::remove(TEMP_CONFIG_FILE);

        error = "Cannot install new SMB configuration";
        return false;
    }

    if (hadOriginal) {
        std::remove(BACKUP_CONFIG_FILE);
    }

    return true;
}

// ============================================================
// AÑADIR SERVIDOR
// ============================================================

bool SambaConnection::addServer(
    const SambaServerConfig& server,
    std::string& error
) {
    error.clear();

    if (!validateServer(server, error)) {
        return false;
    }

    for (const auto& existing : servers) {
        if (existing.name == server.name) {
            error = "A server with this name already exists";
            return false;
        }
    }

    servers.push_back(server);

    if (!saveServers(error)) {
        servers.pop_back();
        return false;
    }

    return true;
}

// ============================================================
// MODIFICAR SERVIDOR
// ============================================================

bool SambaConnection::updateServer(
    size_t index,
    const SambaServerConfig& server,
    std::string& error
) {
    error.clear();

    if (index >= servers.size()) {
        error = "Invalid server index";
        return false;
    }

    if (!validateServer(server, error)) {
        return false;
    }

    for (size_t i = 0; i < servers.size(); ++i) {
        if (i != index && servers[i].name == server.name) {
            error = "A server with this name already exists";
            return false;
        }
    }

    SambaServerConfig previous = servers[index];

    servers[index] = server;

    if (!saveServers(error)) {
        servers[index] = previous;
        return false;
    }

    return true;
}

// ============================================================
// ELIMINAR SERVIDOR
// ============================================================

bool SambaConnection::removeServer(
    size_t index,
    std::string& error
) {
    error.clear();

    if (index >= servers.size()) {
        error = "Invalid server index";
        return false;
    }

    SambaServerConfig previous = servers[index];

    servers.erase(servers.begin() + index);

    if (!saveServers(error)) {
        servers.insert(
            servers.begin() + index,
            previous
        );

        return false;
    }

    return true;
}

// ============================================================
// OBTENER SERVIDORES
// ============================================================

const std::vector<SambaServerConfig>&
SambaConnection::getServers() const {
    return servers;
}

// ============================================================
// CREAR CONTEXTO Y CONECTAR
// ============================================================

struct smb2_context* SambaConnection::createConnectedContext(
    const SambaServerConfig& server,
    const std::string& share,
    std::string& error
) {
    error.clear();

    if (!networkReady) {
        error = "Network unavailable. SD and USB are still available.";
        return nullptr;
    }

    struct smb2_context* newContext = smb2_init_context();

    if (!newContext) {
        error = "Cannot initialize SMB context";
        return nullptr;
    }

    smb2_set_timeout(newContext, 15);
    smb2_set_version(newContext, SMB2_VERSION_ANY);

    if (!server.username.empty()) {
        smb2_set_user(
            newContext,
            server.username.c_str()
        );
    }

    if (!server.password.empty()) {
        smb2_set_password(
            newContext,
            server.password.c_str()
        );
    }

    if (!server.domain.empty()) {
        smb2_set_domain(
            newContext,
            server.domain.c_str()
        );
    }

    const char* username = server.username.empty()
        ? nullptr
        : server.username.c_str();

    const int result = smb2_connect_share(
        newContext,
        server.host.c_str(),
        share.c_str(),
        username
    );

    if (result != 0) {
        const char* smbError = smb2_get_error(newContext);

        error = smbError
            ? smbError
            : "SMB connection failed";

        smb2_destroy_context(newContext);
        return nullptr;
    }

    return newContext;
}

// ============================================================
// DESTRUIR CONTEXTO
// ============================================================

void SambaConnection::destroyContext(
    struct smb2_context* smbContext
) {
    if (!smbContext) {
        return;
    }

    smb2_disconnect_share(smbContext);
    smb2_destroy_context(smbContext);
}

// ============================================================
// CONECTAR A SERVIDOR GUARDADO
// ============================================================

size_t SambaConnection::findServer(const std::string& name, const std::string& host) const {
    for (size_t i = 0; i < servers.size(); ++i)
        if (servers[i].name == name && servers[i].host == host)
            return i;
    return servers.size();
}

bool SambaConnection::connectServer(
    size_t index,
    std::string& error
) {
    error.clear();

    if (index >= servers.size()) {
        error = "Invalid server index";
        return false;
    }

    if (!networkReady) {
        error = "Network unavailable. SD and USB are still available.";
        return false;
    }
    SambaServerConfig login = servers[index];
    if (!login.username.empty() && login.password.empty() &&
        !promptSambaPassword(login.password)) {
        error = "Login cancelled";
        return false;
    }
    return connectTemporaryServer(login, error);
}

// ============================================================
// CONECTAR CON CONFIGURACION TEMPORAL
// ============================================================

bool SambaConnection::connectTemporaryServer(
    const SambaServerConfig& server,
    std::string& error
) {
    error.clear();

    if (!validateServer(server, error)) {
        return false;
    }

    struct smb2_context* newContext =
        createConnectedContext(server, "IPC$", error);

    if (!newContext) {
        return false;
    }

    disconnect();

    context = newContext;

    activeCredentials = server;

    activeServer.name = server.name;
    activeServer.host = server.host;
    activeServer.username = server.username;
    activeServer.domain = server.domain;
    activeServer.share.clear();

    connected = true;

    return true;
}

// ============================================================
// ENUMERAR RECURSOS COMPARTIDOS
// ============================================================

bool SambaConnection::enumerateShares(
    std::vector<SambaShareInfo>& shares,
    std::string& error
) {
    error.clear();
    shares.clear();

    if (!isConnected()) {
        error = "Not connected to an SMB server";
        return false;
    }

    if (!activeServer.share.empty()) {
        error = "Share enumeration requires an IPC$ connection";
        return false;
    }

    struct smb2_share_enum_reply* reply =
        smb2_share_enum_sync(
            context,
            SMB2_SHARE_INFO_1
        );

    if (!reply) {
        const char* smbError = smb2_get_error(context);

        error = smbError
            ? smbError
            : "Cannot enumerate SMB shares";

        return false;
    }

    if (reply->level != SMB2_SHARE_INFO_1) {
        smb2_free_data(context, reply);
        error = "Unexpected SMB share enumeration response";
        return false;
    }

    const uint32_t count = reply->entries_read;

    for (uint32_t i = 0; i < count; ++i) {
        const smb2_share_info_1& entry =
            reply->share_info.info_1[i];

        if (!isVisibleDiskShare(entry)) {
            continue;
        }

        SambaShareInfo share;

        share.name = entry.netname;

        if (entry.remark) {
            share.remark = entry.remark;
        }

        share.type = entry.type;

        shares.push_back(share);
    }

    smb2_free_data(context, reply);

    std::sort(
        shares.begin(),
        shares.end(),
        [](const SambaShareInfo& a, const SambaShareInfo& b) {
            return a.name < b.name;
        }
    );

    return true;
}

// ============================================================
// CONECTAR A UN RECURSO COMPARTIDO
// ============================================================

bool SambaConnection::connectShare(
    const std::string& share,
    std::string& error
) {
    error.clear();

    if (!isConnected()) {
        error = "Not connected to an SMB server";
        return false;
    }

    if (share.empty()) {
        error = "Share name cannot be empty";
        return false;
    }

    if (share.find('/') != std::string::npos ||
        share.find('\\') != std::string::npos ||
        share.find('\0') != std::string::npos) {
        error = "Invalid share name";
        return false;
    }

    if (activeServer.share == share) {
        return true;
    }

    // Crear una nueva conexion antes de destruir la actual.
    // Si falla, conservamos la conexion IPC$ existente.

    struct smb2_context* newContext =
        createConnectedContext(
            activeCredentials,
            share,
            error
        );

    if (!newContext) {
        return false;
    }

    struct smb2_context* oldContext = context;

    context = newContext;

    activeServer.share = share;

    connected = true;

    destroyContext(oldContext);

    return true;
}

// ============================================================
// DESCONECTAR
// ============================================================

void SambaConnection::disconnect() {
    if (context) {
        destroyContext(context);
    }

    context = nullptr;
    connected = false;

    activeCredentials = SambaServerConfig{};
    activeServer = SambaActiveServer{};
}

// ============================================================
// ESTADO DE CONEXION
// ============================================================

bool SambaConnection::isConnected() const {
    return connected && context != nullptr;
}

// ============================================================
// OBTENER CONTEXTO SMB
// ============================================================

struct smb2_context* SambaConnection::getContext() const {
    return context;
}

// ============================================================
// OBTENER SERVIDOR ACTIVO
// ============================================================

const SambaActiveServer*
SambaConnection::getActiveServer() const {
    if (!isConnected()) {
        return nullptr;
    }

    return &activeServer;
}

// ============================================================
// CONTEXTO INDEPENDIENTE PARA REPRODUCCION
// ============================================================

struct smb2_context*
SambaConnection::createPlaybackContext(std::string& error) const {
    error.clear();

    if (!isConnected() || activeServer.share.empty()) {
        error = "SMB share connection is not active";
        return nullptr;
    }

    return createConnectedContext(
        activeCredentials,
        activeServer.share,
        error
    );
}
