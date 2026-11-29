#include "Nfc.h"

#include <nn/nfp.h>

namespace BiscottiWeb {

bool NfcReader::initialize()
{
    m_initialized = nn::nfp::Initialize().IsSuccess();
    return m_initialized;
}

NfcState NfcReader::state() const
{
    return static_cast<NfcState>(nn::nfp::GetNfpState());
}

bool NfcReader::startDetection()
{
    return nn::nfp::StartDetection().IsSuccess();
}

bool NfcReader::mountAndRead(std::string& infoJson)
{
    if (nn::nfp::MountReadOnly().IsFailure())
        return false;
    nn::nfp::ReadOnlyInfo info;
    if (nn::nfp::GetNfpReadOnlyInfo(&info).IsFailure())
        return false;
    infoJson = amiiboInfoJson(info.characterID, info.seriesID, info.numberingID, info.figureType);
    return true;
}

void NfcReader::unmount()
{
    nn::nfp::Unmount();
}

void NfcReader::finalize()
{
    if (!m_initialized)
        return;
    nn::nfp::StopDetection();
    nn::nfp::Finalize();
    m_initialized = false;
}

} // namespace BiscottiWeb
