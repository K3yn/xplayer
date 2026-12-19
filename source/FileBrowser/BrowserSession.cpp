#include "FileBrowser/BrowserSession.h"

namespace {
BrowserSession gSession;
}

BrowserSession& browserSession() {
    return gSession;
}
