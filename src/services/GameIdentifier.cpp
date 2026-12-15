#include "GameIdentifier.hh"

#include "util\Log.hh"
#include "util\Strings.hh"

#include <rc_hash.h>

#include "context\IConsoleContext.hh"
#include "context\IEmulatorMemoryContext.hh"
#include "context\IRcClient.hh"
#include "context\ISessionTracker.hh"

#include "data\context\EmulatorContext.hh"
#include "data\context\GameContext.hh"

#include "services\IAudioSystem.hh"
#include "services\IConfiguration.hh"
#include "services\ILocalStorage.hh"
#include "services\ILoginService.hh"
#include "services\ServiceLocator.hh"

#include "ui\viewmodels\MessageBoxViewModel.hh"
#include "ui\viewmodels\OverlayManager.hh"
#include "ui\viewmodels\UnknownGameViewModel.hh"
#include "ui\viewmodels\WindowManager.hh"

#include <rcheevos/include/rc_api_runtime.h>
#include <rcheevos/src/client/rc_client_server.h>

namespace ra {
namespace services {

static constexpr const wchar_t* KNOWN_HASHES_KEY = L"Hashes";

unsigned int GameIdentifier::IdentifyGame(const BYTE* pROM, size_t nROMSize)
{
    m_nPendingMode = ra::data::context::GameContext::Mode::Normal;

    const auto nConsoleId = ra::services::ServiceLocator::Get<ra::context::IConsoleContext>().Id();
    if (nConsoleId == 0)
    {
        ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(L"Cannot identify game for unknown console.");
        return 0U;
    }

    if (pROM == nullptr || nROMSize == 0)
    {
        m_sPendingHash.clear();
        m_nPendingGameId = 0U;
        return 0U;
    }

    char hash[33];
    if (!rc_hash_generate_from_buffer(hash, nConsoleId, pROM, nROMSize))
    {
        ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(
            L"Could not identify game.",
            L"No hash was generated for the provided content.");
        return 0U;
    }

    return IdentifyHash(hash);
}

static unsigned int FindCompatibilityMatch(const std::string& sHash)
{
    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    if (pGameContext.GetMode() != ra::data::context::GameContext::Mode::CompatibilityTest)
        return 0;

    const auto nGameId = ra::ui::viewmodels::UnknownGameViewModel::GetPreviousAssociation(ra::util::String::Widen(sHash));
    if (nGameId != pGameContext.GameId())
        return 0;

    return nGameId;
}

unsigned int GameIdentifier::IdentifyHash(const std::string& sHash)
{
    if (!ra::services::ServiceLocator::Get<ra::services::ILoginService>().IsLoggedIn())
    {
        if (ra::services::ServiceLocator::Get<ra::services::IConfiguration>().
                IsFeatureEnabled(ra::services::Feature::Offline))
        {
            LoadKnownHashes(m_mKnownHashes);

            if (m_mKnownHashes.find(sHash) == m_mKnownHashes.end())
            {
                ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(
                    L"Cannot load achievements",
                    L"This game was not previously identified and requires a connection to identify it.");
                return 0U;
            }
        }
        else
        {
            ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(
                L"Cannot load achievements",
                L"You must be logged in to load achievements. Please reload the game after logging in.");
            return 0U;
        }
    }

    unsigned int nGameId = 0U;
    m_nPendingMode = ra::data::context::GameContext::Mode::Normal;

    const auto pIter = m_mKnownHashes.find(sHash);
    if (pIter != m_mKnownHashes.end())
    {
        nGameId = pIter->second;
        RA_LOG_INFO("Using previously looked up game ID %u for hash %s", nGameId, sHash);
    }
    else if ((nGameId = FindCompatibilityMatch(sHash)) != 0)
    {
        RA_LOG_INFO("Using previously associated compatibilty test game ID %u for hash %s", nGameId, sHash);
        m_nPendingMode = ra::data::context::GameContext::Mode::CompatibilityTest;
    }
    else
    {
        rc_api_resolve_hash_request_t api_params;
        memset(&api_params, 0, sizeof(api_params));

        api_params.game_hash = sHash.c_str();

        auto& pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>();
        rc_api_request_t api_request;
        auto nResult = rc_api_init_resolve_hash_request_hosted(&api_request, &api_params, pClient.GetHost());
        std::string sErrorMessage = rc_error_str(nResult);

        if (nResult == RC_OK)
        {
            bool bRetry = false;
            int nRetries = 2;
            std::string sResponseBuffer;

            do
            {
                bRetry = false;

                // send the API request
                rc_api_server_response_t api_response;
                pClient.SendRequest(api_request, api_response, sResponseBuffer);

                // process the response
                rc_api_resolve_hash_response_t response;
                nResult = rc_api_process_resolve_hash_server_response(&response, &api_response);
                if (nResult == RC_OK)
                {
                    nGameId = response.game_id;
                    if (nGameId == 0) // Unknown
                    {
                        RA_LOG_INFO("Could not identify game with hash %s", sHash);

                        auto sEstimatedGameTitle = ra::services::ServiceLocator::Get<ra::data::context::EmulatorContext>().GetGameTitle();

                        ra::ui::viewmodels::UnknownGameViewModel vmUnknownGame;
                        vmUnknownGame.InitializeGameTitles();
                        vmUnknownGame.SetSystemName(ra::services::ServiceLocator::Get<ra::context::IConsoleContext>().Name());
                        vmUnknownGame.SetChecksum(ra::util::String::Widen(sHash));
                        vmUnknownGame.SetEstimatedGameName(ra::util::String::Widen(sEstimatedGameTitle));
                        vmUnknownGame.SetNewGameName(vmUnknownGame.GetEstimatedGameName());

                        if (vmUnknownGame.ShowModal() == ra::ui::DialogResult::OK)
                        {
                            nGameId = vmUnknownGame.GetSelectedGameId();

                            if (vmUnknownGame.GetTestMode())
                                m_nPendingMode = ra::data::context::GameContext::Mode::CompatibilityTest;
                        }
                    }
                    else
                    {
                        RA_LOG_INFO("Successfully looked up game with ID %u", nGameId);
                        m_mKnownHashes.insert_or_assign(sHash, nGameId);
                    }
                }
                else
                {
                    bRetry = rc_client_should_retry(&api_response);
                    if (!bRetry)
                    {
                        if (response.response.error_message)
                            sErrorMessage = response.response.error_message;
                        else
                            sErrorMessage = rc_error_str(nResult);
                    }
                }

                rc_api_destroy_resolve_hash_response(&response);

                if (!bRetry)
                    break;

                if (nRetries == 0)
                    break;
                --nRetries;

                pClient.Rest();
            } while (true);
        }

        rc_api_destroy_request(&api_request);

        if (nResult != RC_OK)
            ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(L"Could not identify game.", ra::util::String::Widen(sErrorMessage));
    }

    // store the hash and game id - will be used by _RA_ActivateGame (if called)
    m_sPendingHash = sHash;
    m_nPendingGameId = nGameId;

    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    if (nGameId != 0 && nGameId == pGameContext.GameId())
    {
        // same as currently loaded rom. assume user is switching disks and _RA_ActivateGame won't be called.
        // update the hash now. if it does get called, this is redundant.
        pGameContext.SetGameHash(sHash);
        pGameContext.SetMode(m_nPendingMode);
    }

    return nGameId;
}

void GameIdentifier::ActivateGame(unsigned int nGameId)
{
    if (nGameId != 0)
    {
        if (!ra::services::ServiceLocator::Get<ra::services::ILoginService>().IsLoggedIn())
        {
            if (!ra::services::ServiceLocator::Get<ra::services::IConfiguration>().
                    IsFeatureEnabled(ra::services::Feature::Offline))
            {
                ra::ui::viewmodels::MessageBoxViewModel::ShowErrorMessage(
                    L"Cannot load achievements",
                    L"You must be logged in to load achievements. Please reload the game after logging in.");
                return;
            }
        }

        RA_LOG_INFO("Loading game %u", nGameId);

        auto& pOverlayManager = ra::services::ServiceLocator::GetMutable<ra::ui::viewmodels::OverlayManager>();
        pOverlayManager.ClearPopups();

        auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
        pGameContext.LoadGame(nGameId, m_sPendingHash, m_nPendingMode);
        pGameContext.SetGameHash((nGameId == m_nPendingGameId) ? m_sPendingHash : "");

        ra::services::ServiceLocator::GetMutable<ra::context::ISessionTracker>().BeginSession(nGameId);
    }
    else
    {
        RA_LOG_INFO("Unloading current game");

        ra::services::ServiceLocator::GetMutable<ra::context::ISessionTracker>().EndSession();

        auto& pOverlayManager = ra::services::ServiceLocator::GetMutable<ra::ui::viewmodels::OverlayManager>();
        pOverlayManager.ClearPopups();

        auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
        pGameContext.LoadGame(0U, m_sPendingHash, m_nPendingMode);
        pGameContext.SetGameHash((m_nPendingGameId == 0) ? m_sPendingHash : "");
    }

    ra::services::ServiceLocator::GetMutable<ra::context::IEmulatorMemoryContext>().ResetMemoryModified();
}

void GameIdentifier::IdentifyAndActivateGame(const BYTE* pROM, size_t nROMSize)
{
    const auto nGameId = IdentifyGame(pROM, nROMSize);
    ActivateGame(nGameId);

    if (nGameId == 0 && pROM && nROMSize)
    {
        // game did not resolve, but still want to display "Playing GAMENAME" in Rich Presence
        auto sEstimatedGameTitle = ra::util::String::Widen(ra::services::ServiceLocator::Get<ra::data::context::EmulatorContext>().GetGameTitle());
        if (sEstimatedGameTitle.empty())
            sEstimatedGameTitle = L"Unknown";

        auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
        pGameContext.SetGameTitle(sEstimatedGameTitle);
    }
}

void GameIdentifier::LoadKnownHashes(std::map<std::string, unsigned>& mHashes)
{
    auto& pLocalStorage = ra::services::ServiceLocator::GetMutable<ra::services::ILocalStorage>();
    auto pFile = pLocalStorage.ReadText(ra::services::StorageItemType::HashMapping, KNOWN_HASHES_KEY);
    if (pFile != nullptr)
    {
        std::string sLine;
        while (pFile->GetLine(sLine))
        {
            ra::util::Tokenizer pTokenizer(sLine);
            const auto sHash = pTokenizer.ReadTo('=');
            if (sHash.length() == 32)
            {
                pTokenizer.Advance(); // '='
                auto nID = pTokenizer.ReadNumber();
                mHashes[std::string(sHash)] = nID;
            }
        }
    }
}

void GameIdentifier::AddHash(const std::string& sHash, unsigned nGameId)
{
    m_mKnownHashes.insert_or_assign(sHash, nGameId);
}

void GameIdentifier::SaveKnownHashes(std::map<std::string, unsigned>& mHashes)
{
    auto& pLocalStorage = ra::services::ServiceLocator::GetMutable<ra::services::ILocalStorage>();
    auto pFile = pLocalStorage.WriteText(ra::services::StorageItemType::HashMapping, KNOWN_HASHES_KEY);
    if (pFile != nullptr)
    {
        std::string sLine;
        for (const auto& pPair : mHashes)
        {
            sLine = ra::util::String::Printf("%s=%u", pPair.first, pPair.second);
            pFile->WriteLine(sLine);
        }
    }
}

void GameIdentifier::SaveKnownHashes() const
{
    if (m_mKnownHashes.empty())
        return;

    bool bChanged = false;
    std::map<std::string, unsigned> mHashes;
    LoadKnownHashes(mHashes);

    for (const auto& pPair : m_mKnownHashes)
    {
        const auto pIter = mHashes.find(pPair.first);
        if (pIter == mHashes.end() || pIter->second != pPair.second)
        {
            mHashes[pPair.first] = pPair.second;
            bChanged = true;
        }
    }

    if (bChanged)
        SaveKnownHashes(mHashes);
}

} // namespace services
} // namespace ra
