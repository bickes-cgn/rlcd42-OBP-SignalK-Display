// Access request to the Signal K server (Signal K "device access request"):
// the device asks for access, the user approves it in the server's admin page
// (Security -> Access Requests) and the device fetches its token by itself.
// The request is sent automatically when the server refuses the connection, or by hand
// from the web interface (e.g. to get write access for the anchor plugin).
#pragma once
#include <Arduino.h>

namespace SkAuth {

enum State : uint8_t {
    NONE,       // nothing requested
    PENDING,    // waiting for the approval on the server
    GRANTED,    // token received
    DENIED,     // refused by the user on the server
    REFUSED,    // the server does not accept device requests
    NO_SECURITY,// the server has no access control: no token needed
    BUSY,       // the server still has an older request of this device
    EXPIRED,    // the server no longer knows the request (not approved within an hour, restart)
    FAILED      // server not reachable or unexpected answer
};

void begin(const String &deviceName, const String &token);
String token();             // current token, "" = none (thread-safe)
State state();
const char *stateKey();     // for the web interface
const char *stateText();    // for the system page, "" = nothing to tell
void request();             // ask for a (new) token; sent by the Signal K task

// Called by the Signal K task; true = new token, connect again.
bool loop(const String &server, bool connected);

// Main loop: a new token that has to be written to the configuration.
bool unsavedToken(String &token);
void tokenSaved();
void saveFailed();          // try again after the next restart

} // namespace SkAuth
