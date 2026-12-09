#include "OverlayLeaderboardsPageViewModel.hh"

#include "util\Strings.hh"

#include "context\IRcClient.hh"
#include "context\UserContext.hh"

#include "data\context\GameContext.hh"

#include "ui\OverlayTheme.hh"

#include "ui\viewmodels\WindowManager.hh"

#include "util\Log.hh"

#include <rc_api_info.h>

#include <rcheevos\src\runtime\rc_format.h>
#include <rcheevos\src\client\rc_client_game.h>
#include <rcheevos\src\client\rc_client_internal.h>

namespace ra {
namespace ui {
namespace viewmodels {

static void SetLeaderboard(OverlayListPageViewModel::ItemViewModel& vmItem,
                           const rc_client_leaderboard_t& pLeaderboard)
{
    vmItem.SetId(pLeaderboard.id);
    vmItem.SetLabel(ra::util::String::Widen(pLeaderboard.title));
    vmItem.SetDetail(ra::util::String::Widen(pLeaderboard.description));
    vmItem.SetCollapsed(false);

    switch (pLeaderboard.state)
    {
        case RC_CLIENT_LEADERBOARD_STATE_ACTIVE:
            vmItem.SetProgressString(L"");
            vmItem.SetProgressPercentage(0.0f);
            vmItem.SetDisabled(false);
            break;

        case RC_CLIENT_LEADERBOARD_STATE_TRACKING:
            vmItem.SetProgressString(ra::util::String::Widen(pLeaderboard.tracker_value));
            vmItem.SetProgressPercentage(-1.0f);
            vmItem.SetDisabled(false);
            break;

        case RC_CLIENT_LEADERBOARD_STATE_DISABLED:
            vmItem.SetProgressString(L"");
            vmItem.SetProgressPercentage(0.0f);
            vmItem.SetDisabled(true);
            break;

        default: // INACTIVE
            vmItem.SetProgressString(L"");
            vmItem.SetProgressPercentage(0.0f);
            vmItem.SetDisabled(false);
            break;
    }
}

void OverlayLeaderboardsPageViewModel::Refresh()
{
    OverlayListPageViewModel::Refresh();

    // title
    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    SetTitle(pGameContext.GameTitle());
    m_bHasDetail = true;

    // leaderboard list
    auto* pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>().GetClient();

    std::vector<rc_client_subset_info_t*> vDeactivatedSubsets;
    const auto& pAssetList = ra::services::ServiceLocator::Get<ra::ui::viewmodels::WindowManager>().AssetList;
    if (pAssetList.GetCategoryFilter() == ra::ui::viewmodels::AssetListViewModel::CategoryFilter::Promoted)
    {
        // disable local subset while we build the list
        auto* pSubset = pClient->game ? pClient->game->subsets : nullptr;
        for (; pSubset; pSubset = pSubset->next)
        {
            if (!pSubset->active)
                continue;

            if (pSubset->public_.id == ra::data::models::AchievementSetModel::LocalId)
            {
                vDeactivatedSubsets.push_back(pSubset);
                pSubset->active = 0;
            }
        }
    }

    const auto* pLeaderboardList = rc_client_create_leaderboard_list(pClient, RC_CLIENT_LEADERBOARD_LIST_GROUPING_TRACKING);

    for (auto* pSubset : vDeactivatedSubsets)
        pSubset->active = 1;

    size_t nIndex = 0;
    size_t nNumberOfLeaderboards = 0;
    m_mHeaderKeys.clear();
    m_vItems.BeginUpdate();

    const auto* pBucket = pLeaderboardList->buckets;
    if (pBucket != nullptr)
    {
        const bool bCanCollapseHeaders = GetCanCollapseHeaders();
        const rc_client_leaderboard_bucket_t* pBucketStop = pBucket + pLeaderboardList->num_buckets;
        for (; pBucket < pBucketStop; ++pBucket)
        {
            auto& pvmHeader = GetNextItem(&nIndex);
            SetHeader(pvmHeader, ra::util::String::Widen(pBucket->label));

            bool bCollapsed = false;
            if (bCanCollapseHeaders)
            {
                const auto nKey = pBucket->subset_id << 5 | pBucket->bucket_type;
                m_mHeaderKeys[nIndex - 1] = nKey;
                const auto pIter = m_mCollapseState.find(nKey);
                if (pIter != m_mCollapseState.end())
                    bCollapsed = pIter->second;
            }

            pvmHeader.SetCollapsed(bCollapsed);

            if (!bCollapsed)
            {
                const auto* pLeaderboard = pBucket->leaderboards;
                Expects(pLeaderboard != nullptr);
                const rc_client_leaderboard_t* const* pLeaderboardStop = pLeaderboard + pBucket->num_leaderboards;
                for (; pLeaderboard < pLeaderboardStop; ++pLeaderboard)
                {
                    auto& pvmLeaderboard = GetNextItem(&nIndex);
                    SetLeaderboard(pvmLeaderboard, **pLeaderboard);
                }
            }

            nNumberOfLeaderboards += pBucket->num_leaderboards;
        }
    }

    while (m_vItems.Count() > nIndex)
        m_vItems.RemoveAt(m_vItems.Count() - 1);

    m_vItems.EndUpdate();

    // summary
    if (nNumberOfLeaderboards == 0)
        SetSubTitle(L"No leaderboards present");
    else
        SetSubTitle(ra::util::String::Printf(L"%u leaderboards present", nNumberOfLeaderboards));
}

bool OverlayLeaderboardsPageViewModel::OnHeaderClicked(ItemViewModel& vmItem)
{
    for (const auto pair : m_mHeaderKeys)
    {
        const auto* vmHeader = m_vItems.GetItemAt(pair.first);
        if (vmHeader == &vmItem)
        {
            m_mCollapseState[pair.second] = !vmItem.IsCollapsed();
            Refresh();
            return true;
        }
    }

    return false;
}

const wchar_t* OverlayLeaderboardsPageViewModel::GetPrevButtonText() const noexcept
{
    if (m_bDetail)
        return L"";

    return L"Achievements";
}

const wchar_t* OverlayLeaderboardsPageViewModel::GetNextButtonText() const noexcept
{
    if (m_bDetail)
        return L"";

    return L"Following";
}

void OverlayLeaderboardsPageViewModel::RenderDetail(ra::ui::drawing::ISurface& pSurface, int nX, int nY, _UNUSED int nWidth, int nHeight) const
{
    const auto* pLeaderboard = m_vItems.GetItemAt(GetSelectedItemIndex());
    if (pLeaderboard == nullptr)
        return;

    const auto& pTheme = ra::services::ServiceLocator::Get<ra::ui::OverlayTheme>();
    const auto nFont = pSurface.LoadFont(pTheme.FontOverlay(), pTheme.FontSizeOverlayHeader(), ra::ui::FontStyles::Normal);
    const auto nSubFont = pSurface.LoadFont(pTheme.FontOverlay(), pTheme.FontSizeOverlaySummary(), ra::ui::FontStyles::Normal);

    pSurface.WriteText(nX, nY + 4, nFont, pTheme.ColorOverlayText(), pLeaderboard->GetLabel());
    pSurface.WriteText(nX, nY + 4 + 26, nSubFont, pTheme.ColorOverlaySubText(), pLeaderboard->GetDetail());
    nY += 64;

    const auto pDetail = m_vLeaderboardRanks.find(pLeaderboard->GetId());
    if (pDetail == m_vLeaderboardRanks.end())
        return;

    gsl::index nIndex = 0;
    while (nY + 20 < nHeight)
    {
        const auto* pEntry = pDetail->second.GetItemAt(nIndex);
        if (pEntry == nullptr)
            break;

        const auto nColor = pEntry->IsDisabled() ? pTheme.ColorOverlaySelectionText() : pTheme.ColorOverlaySubText();
        pSurface.WriteText(nX, nY, nSubFont, nColor, std::to_wstring(pEntry->GetId()));
        pSurface.WriteText(nX + 60, nY, nSubFont, nColor, pEntry->GetLabel());
        pSurface.WriteText(nX + 260, nY, nSubFont, nColor, pEntry->GetDetail());

        ++nIndex;
        nY += 20;
    }
}

void OverlayLeaderboardsPageViewModel::FetchItemDetail(ItemViewModel& vmItem)
{
    const auto nLeaderboardId = vmItem.GetId();
    if (m_vLeaderboardRanks.find(nLeaderboardId) != m_vLeaderboardRanks.end()) // already populated
        return;

    const auto& pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>();
    GSL_SUPPRESS_TYPE1 const auto* pLeaderboard =
        reinterpret_cast<const rc_client_leaderboard_info_t*>(rc_client_get_leaderboard_info(pClient.GetClient(), nLeaderboardId));
    if (pLeaderboard == nullptr)
        return;

    m_vLeaderboardRanks.emplace(nLeaderboardId, ViewModelCollection<ItemViewModel>());

    rc_api_fetch_leaderboard_info_request_t api_params;
    memset(&api_params, 0, sizeof(api_params));
    api_params.leaderboard_id = nLeaderboardId;
    api_params.count = 11;

    const auto& pUserContext = ra::services::ServiceLocator::Get<ra::context::UserContext>();
    api_params.username = pUserContext.GetUsername().c_str();

    rc_api_request_t api_request;
    const auto nResult = rc_api_init_fetch_leaderboard_info_request_hosted(&api_request, &api_params, pClient.GetHost());

    if (nResult != RC_OK)
    {
        RA_LOG_ERR("Error constructing leaderboard info request: %s", rc_error_str(nResult));

        // TODO: handle error
        //
        // const auto pIter = m_vLeaderboardRanks.find(nLeaderboardId);
        // if (pIter != m_vLeaderboardRanks.end())
        //     pIter->second.SetWonBy(ra::util::String::Widen(rc_error_str(nResult)));
    }
    else
    {
        // send the API request
        pClient.DispatchRequest(api_request, [this, nLeaderboardId](const rc_api_server_response_t& api_response, void*)
        {
            // process the response
            rc_api_fetch_leaderboard_info_response_t response;
            const auto nResult = rc_api_process_fetch_leaderboard_info_server_response(&response, &api_response);

            const auto pIter = m_vLeaderboardRanks.find(nLeaderboardId);
            if (pIter == m_vLeaderboardRanks.end())
                return;

            auto& vmLeaderboard = pIter->second;
            if (nResult != RC_OK)
            {
                const char* sErrorMessage = response.response.error_message;
                if (!sErrorMessage)
                    sErrorMessage = rc_error_str(nResult);

                RA_LOG_ERR("Error processing leaderboard info response: %s", sErrorMessage);

                // TODO: report error
                // vmLeaderboard.SetWonBy(ra::util::String::Widen(sErrorMessage));
            }
            else
            {
                char sBuffer[64] = "";
                const auto& sUsername = ra::services::ServiceLocator::Get<ra::context::UserContext>().GetDisplayName();
                for (size_t i = 0; i < response.num_entries; ++i)
                {
                    const auto* pEntry = &response.entries[i];

                    auto& vmEntry = vmLeaderboard.Add();
                    vmEntry.SetId(pEntry->rank);
                    vmEntry.SetLabel(ra::util::String::Widen(pEntry->username));

                    rc_format_value(sBuffer, sizeof(sBuffer), pEntry->score, response.format);
                    vmEntry.SetDetail(ra::util::String::Widen(sBuffer));

                    if (pEntry->username == sUsername)
                        vmEntry.SetDisabled(true);
                }
            }

            rc_api_destroy_fetch_leaderboard_info_response(&response);

            ForceRedraw();
        }, nullptr);
    }

    rc_api_destroy_request(&api_request);
}

} // namespace viewmodels
} // namespace ui
} // namespace ra
