// The console's NFC reader through nn::nfp, read only.

#pragma once

#include "Amiibo.h"

#include <string>

namespace BiscottiWeb {

class NfcReader {
public:
    bool initialize();
    NfcState state() const;
    bool startDetection();
    // Mounts the tag found without write access and reads its figure ids as JSON for a page's event.
    bool mountAndRead(std::string& infoJson);
    void unmount();
    void finalize();

private:
    bool m_initialized { false };
};

} // namespace BiscottiWeb
