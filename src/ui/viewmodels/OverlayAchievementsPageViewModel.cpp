#include "OverlayAchievementsPageViewModel.hh"

#include "util\Strings.hh"

#include "context\IRcClient.hh"
#include "context\UserContext.hh"

#include "data\context\GameContext.hh"
#include "data\context\SessionTracker.hh"

#include "services\AchievementRuntime.hh"

#include "ui\OverlayTheme.hh"

#include "ui\viewmodels\WindowManager.hh"

#include "util\Log.hh"

#include <rc_api_info.h>

#include <rcheevos\src\client\rc_client_game.h>
#include <rcheevos\src\client\rc_client_internal.h>

namespace ra {
namespace ui {
namespace viewmodels {

const StringModelProperty OverlayAchievementsPageViewModel::UnlockedAchievementsProperty("OverlayAchievementsPageViewModel", "UnlockedAchievements", L"");

const StringModelProperty OverlayAchievementsPageViewModel::AchievementViewModel::CreatedDateProperty("AchievementViewModel", "CreatedDate", L"");
const StringModelProperty OverlayAchievementsPageViewModel::AchievementViewModel::ModifiedDateProperty("AchievementViewModel", "ModifiedDate", L"");
const StringModelProperty OverlayAchievementsPageViewModel::AchievementViewModel::WonByProperty("AchievementViewModel", "WonBy", L"");

static void SetImage(OverlayListPageViewModel::ItemViewModel& vmItem, const std::string& sBadgeName, bool bLocked)
{
    std::string sImageName = sBadgeName;
    if (bLocked && !ra::util::String::StartsWith(sBadgeName, "local")) // local images don't have _lock equivalents
    {
        sImageName += "_lock";
        vmItem.SetDisabled(true);
    }
    else
    {
        vmItem.SetDisabled(false);
    }

    vmItem.Image.ChangeReference(ra::ui::ImageType::Badge, sImageName);
}

static void SetAchievement(OverlayListPageViewModel::ItemViewModel& vmItem,
                           const rc_client_achievement_t& pAchievement)
{
    vmItem.SetId(pAchievement.id);
    vmItem.SetLabel(ra::util::String::Printf(L"%s (%s %s)", pAchievement.title, pAchievement.points,
                                     (pAchievement.points == 1) ? "point" : "points"));
    vmItem.SetDetail(ra::util::String::Widen(pAchievement.description));
    vmItem.SetCollapsed(false);

    std::string sBadgeName = ra::services::AchievementRuntime::GetAchievementBadge(pAchievement);

    switch (pAchievement.state)
    {
        case RC_CLIENT_ACHIEVEMENT_STATE_ACTIVE:
            SetImage(vmItem, sBadgeName, true);

            if (pAchievement.measured_progress[0])
            {
                vmItem.SetProgressString(ra::util::String::Widen(pAchievement.measured_progress));
                vmItem.SetProgressPercentage(pAchievement.measured_percent / 100.0f);
            }
            else
            {
                vmItem.SetProgressString(L"");
                vmItem.SetProgressPercentage(0.0f);
            }
            break;

        case RC_CLIENT_ACHIEVEMENT_STATE_UNLOCKED:
            SetImage(vmItem, sBadgeName, false);
            vmItem.SetProgressString(L"");
            vmItem.SetProgressPercentage(0.0f);
            break;

        default: // DISABLED/INACTIVE
            SetImage(vmItem, sBadgeName, true);
            vmItem.SetProgressString(L"");
            vmItem.SetProgressPercentage(0.0f);
            break;
    }
}

void OverlayAchievementsPageViewModel::Refresh()
{
    OverlayListPageViewModel::Refresh();

    if (m_pMissableSurface == nullptr)
    {
        #include "..\data\missable.h"
        m_pMissableSurface = LoadDecorator(MISSABLE_PIXELS, 20, 20);

        #include "..\data\progression.h"
        m_pProgressionSurface = LoadDecorator(PROGRESSION_PIXELS, 20, 20);

        #include "..\data\win-condition.h"
        m_pWinConditionSurface = LoadDecorator(WIN_CONDITION_PIXELS, 20, 20);
    }

    // title
    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    const auto& sTitle = pGameContext.GameTitle();
    if (sTitle.empty())
        SetTitle(L"No Game Loaded");
    else
        SetTitle(pGameContext.GameTitle());
    m_bHasDetail = true;

    // achievement list
    auto* pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>().GetClient();

    std::vector<rc_client_subset_info_t*> vDeactivatedSubsets;
    int nCategory = RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED_AND_UNPROMOTED;
    const auto& pAssetList = ra::services::ServiceLocator::Get<ra::ui::viewmodels::WindowManager>().AssetList;
    if (pAssetList.GetCategoryFilter() == ra::ui::viewmodels::AssetListViewModel::CategoryFilter::Promoted)
    {
        nCategory = RC_CLIENT_ACHIEVEMENT_CATEGORY_PROMOTED;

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

    auto* pAchievementList = rc_client_create_achievement_list(pClient, nCategory,
        RC_CLIENT_ACHIEVEMENT_LIST_GROUPING_PROGRESS);

    for (auto* pSubset : vDeactivatedSubsets)
        pSubset->active = 1;

    size_t nIndex = 0;
    size_t nNumberOfAchievements = 0;
    m_mHeaderKeys.clear();
    m_vItems.BeginUpdate();

    const auto* pBucket = pAchievementList->buckets;
    if (pBucket != nullptr)
    {
        const bool bCanCollapseHeaders = GetCanCollapseHeaders();
        const auto* pBucketStop = pBucket + pAchievementList->num_buckets;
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
                {
                    bCollapsed = pIter->second;
                }
                else
                {
                    switch (pBucket->bucket_type)
                    {
                        case RC_CLIENT_ACHIEVEMENT_BUCKET_UNLOCKED:
                        case RC_CLIENT_ACHIEVEMENT_BUCKET_UNPROMOTED:
                            bCollapsed = true;
                            break;
                    }
                }
            }

            pvmHeader.SetCollapsed(bCollapsed);

            if (!bCollapsed)
            {
                const auto* pAchievement = pBucket->achievements;
                Expects(pAchievement != nullptr);
                const rc_client_achievement_t* const* pAchievementStop = pAchievement + pBucket->num_achievements;
                for (; pAchievement < pAchievementStop; ++pAchievement)
                {
                    auto& pvmAchievement = GetNextItem(&nIndex);
                    SetAchievement(pvmAchievement, **pAchievement);

                    switch ((*pAchievement)->type)
                    {
                        case RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE:
                            pvmAchievement.SetDecorator(m_pMissableSurface.get());
                            break;
                        case RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION:
                            pvmAchievement.SetDecorator(m_pProgressionSurface.get());
                            break;
                        case RC_CLIENT_ACHIEVEMENT_TYPE_WIN:
                            pvmAchievement.SetDecorator(m_pWinConditionSurface.get());
                            break;
                        default:
                            pvmAchievement.SetDecorator(nullptr);
                            break;
                    }
                }
            }

            nNumberOfAchievements += pBucket->num_achievements;
        }
    }

    while (m_vItems.Count() > nIndex)
        m_vItems.RemoveAt(m_vItems.Count() - 1);

    m_vItems.EndUpdate();

    free(pAchievementList);

    // summary
    rc_client_user_game_summary_t summary;
    rc_client_get_user_game_summary(pClient, &summary);
    if (nNumberOfAchievements == 0)
    {
        SetSubTitle(L"No achievements present");
    }
    else if (summary.num_promoted_achievements > 0)
    {
        SetSubTitle(ra::util::String::Printf(L"%u of %u achievements",
            summary.num_unlocked_achievements, summary.num_promoted_achievements));

        m_sSummary = ra::util::String::Printf(L"%d of %d points", summary.points_unlocked, summary.points_available);
    }
    else
    {
        SetSubTitle(ra::util::String::Printf(L"%u achievements present", nNumberOfAchievements));
    }

    // playtime
    if (pGameContext.GameId() == 0)
    {
        SetTitleDetail(m_sSummary);
    }
    else
    {
        const auto nPlayTimeSeconds = ra::services::ServiceLocator::Get<ra::data::context::SessionTracker>().GetTotalPlaytime(pGameContext.GameId());
        const auto nPlayTimeMinutes = std::chrono::duration_cast<std::chrono::minutes>(nPlayTimeSeconds).count();
        SetTitleDetail(ra::util::String::Printf(L"%s - %dh%02dm", m_sSummary, nPlayTimeMinutes / 60, nPlayTimeMinutes % 60));
        m_fElapsed = static_cast<double>(nPlayTimeSeconds.count() % 60);
    }

    EnsureSelectedItemIndexValid();
}

bool OverlayAchievementsPageViewModel::Update(double fElapsed)
{
    const bool bUpdated = OverlayListPageViewModel::Update(fElapsed);

    if (m_fElapsed < 60.0)
        return bUpdated;

    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    const auto nPlayTimeSeconds = ra::services::ServiceLocator::Get<ra::data::context::SessionTracker>().GetTotalPlaytime(pGameContext.GameId());
    const auto nPlayTimeMinutes = std::chrono::duration_cast<std::chrono::minutes>(nPlayTimeSeconds).count();
    SetTitleDetail(ra::util::String::Printf(L"%s - %dh%02dm", m_sSummary, nPlayTimeMinutes / 60, nPlayTimeMinutes % 60));

    do
    {
        m_fElapsed -= 60.0;
    } while (m_fElapsed > 60.0);

    return true;
}

bool OverlayAchievementsPageViewModel::OnHeaderClicked(ItemViewModel& vmItem)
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

const wchar_t* OverlayAchievementsPageViewModel::GetPrevButtonText() const noexcept
{
    if (m_bDetail)
        return L"";

    return L"Recent Games";
}

const wchar_t* OverlayAchievementsPageViewModel::GetNextButtonText() const noexcept
{
    if (m_bDetail)
        return L"";

    return L"Leaderboards";
}

void OverlayAchievementsPageViewModel::RenderDetail(ra::ui::drawing::ISurface& pSurface, int nX, int nY, int nWidth, int nHeight) const
{
    const auto* pAchievement = m_vItems.GetItemAt(GetSelectedItemIndex());
    if (pAchievement == nullptr)
        return;

    const auto& pTheme = ra::services::ServiceLocator::Get<ra::ui::OverlayTheme>();
    const auto nFont = pSurface.LoadFont(pTheme.FontOverlay(), pTheme.FontSizeOverlayHeader(), ra::ui::FontStyles::Normal);
    const auto nSubFont = pSurface.LoadFont(pTheme.FontOverlay(), pTheme.FontSizeOverlaySummary(), ra::ui::FontStyles::Normal);
    const auto nDetailFont = pSurface.LoadFont(pTheme.FontOverlay(), pTheme.FontSizeOverlayDetail(), ra::ui::FontStyles::Normal);
    constexpr auto nAchievementSize = 64;

    pSurface.DrawImage(nX, nY, nAchievementSize, nAchievementSize, pAchievement->Image);

    pSurface.WriteText(nX + nAchievementSize + 12, nY + 4, nFont, pTheme.ColorOverlayText(), pAchievement->GetLabel());
    pSurface.WriteText(nX + nAchievementSize + 12, nY + 4 + 26, nSubFont, pTheme.ColorOverlaySubText(), pAchievement->GetDetail());

    const auto* pDecorator = pAchievement->GetDecorator();
    if (pDecorator != nullptr)
        pSurface.DrawSurface(nWidth - 5 - pDecorator->GetWidth(), nY + 6, *pDecorator);

    const auto pDetail = m_vAchievementDetails.find(pAchievement->GetId());
    if (pDetail == m_vAchievementDetails.end())
        return;

    nY += nAchievementSize + 8;

    const auto szDetail = pSurface.MeasureText(nDetailFont, L"M");
    pSurface.WriteText(nX, nY, nDetailFont, pTheme.ColorOverlaySubText(), L"Created: " + pDetail->second.GetCreatedDate());
    nY += szDetail.Height;
    pSurface.WriteText(nX, nY, nDetailFont, pTheme.ColorOverlaySubText(), L"Modified: " + pDetail->second.GetModifiedDate());
    nY += szDetail.Height + 8;

    const auto sWonBy = pDetail->second.GetWonBy();
    if (sWonBy.empty())
        return;

    pSurface.WriteText(nX, nY, nSubFont, pTheme.ColorOverlaySubText(), sWonBy);
    pSurface.WriteText(nX, nY + 30, nFont, pTheme.ColorOverlayText(), L"Recent Winners:");
    nY += 60;

    gsl::index nIndex = 0;
    while (nY + 20 < nHeight)
    {
        const auto* pWinner = pDetail->second.RecentWinners.GetItemAt(nIndex);
        if (pWinner == nullptr)
            break;

        const auto nColor = pWinner->IsDisabled() ? pTheme.ColorOverlaySelectionText() : pTheme.ColorOverlaySubText();
        pSurface.WriteText(nX, nY, nSubFont, nColor, pWinner->GetLabel());
        pSurface.WriteText(nX + 200, nY, nSubFont, nColor, pWinner->GetDetail());

        ++nIndex;
        nY += 20;
    }
}

void OverlayAchievementsPageViewModel::FetchItemDetail(ItemViewModel& vmItem)
{
    const auto nAchievementID = vmItem.GetId();
    if (m_vAchievementDetails.find(nAchievementID) != m_vAchievementDetails.end()) // already populated
        return;

    const auto& pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>();
    GSL_SUPPRESS_TYPE1 const auto* pAchievement =
        reinterpret_cast<const rc_client_achievement_info_t*>(rc_client_get_achievement_info(pClient.GetClient(), nAchievementID));
    if (pAchievement == nullptr)
        return;

    auto& vmAchievement = m_vAchievementDetails[nAchievementID];
    vmAchievement.SetCreatedDate(ra::util::String::FormatDateTime(pAchievement->created_time));
    vmAchievement.SetModifiedDate(ra::util::String::FormatDateTime(pAchievement->updated_time));

    if (nAchievementID >= ra::data::models::GameAssets::FirstLocalId)
    {
        vmAchievement.SetWonBy(L"Local Achievement");
        return;
    }

    rc_api_fetch_achievement_info_request_t api_params;
    memset(&api_params, 0, sizeof(api_params));

    const auto& pUserContext = ra::services::ServiceLocator::Get<ra::context::UserContext>();
    api_params.username = pUserContext.GetUsername().c_str();
    api_params.api_token = pUserContext.GetApiToken().c_str();

    api_params.achievement_id = nAchievementID;
    api_params.first_entry = 1;
    api_params.count = 10;

    rc_api_request_t api_request;
    const auto nResult = rc_api_init_fetch_achievement_info_request_hosted(&api_request, &api_params, pClient.GetHost());

    if (nResult != RC_OK)
    {
        RA_LOG_ERR("Error constructing achievement info request: %s", rc_error_str(nResult));

        const auto pIter = m_vAchievementDetails.find(nAchievementID);
        if (pIter != m_vAchievementDetails.end())
            pIter->second.SetWonBy(ra::util::String::Widen(rc_error_str(nResult)));
    }
    else
    {
        // send the API request
        pClient.DispatchRequest(api_request, [this, nAchievementID](const rc_api_server_response_t& api_response, void*)
        {
            // process the response
            rc_api_fetch_achievement_info_response_t response;
            const auto nResult = rc_api_process_fetch_achievement_info_server_response(&response, &api_response);

            const auto pIter = m_vAchievementDetails.find(nAchievementID);
            if (pIter == m_vAchievementDetails.end())
                return;

            auto& vmAchievement = pIter->second;
            if (nResult != RC_OK)
            {
                const char* sErrorMessage = response.response.error_message;
                if (!sErrorMessage)
                    sErrorMessage = rc_error_str(nResult);

                RA_LOG_ERR("Error processing achievement info response: %s", sErrorMessage);

                vmAchievement.SetWonBy(ra::util::String::Widen(sErrorMessage));
            }
            else
            {
                vmAchievement.SetWonBy(ra::util::String::Printf(L"Won by %u of %u (%1.0f%%)",
                    response.num_awarded, response.num_players,
                    (static_cast<double>(response.num_awarded) * 100) / response.num_players));

                const auto& sUsername = ra::services::ServiceLocator::Get<ra::context::UserContext>().GetDisplayName();
                for (size_t i = 0; i < response.num_recently_awarded; ++i)
                {
                    const auto* pAwarded = &response.recently_awarded[i];

                    auto& vmWinner = vmAchievement.RecentWinners.Add();
                    vmWinner.SetDetail(ra::util::String::Printf(L"%s (%s)",
                        ra::util::String::FormatDateTime(pAwarded->awarded),
                        ra::util::String::FormatDateRecent(pAwarded->awarded)));

                    vmWinner.SetLabel(ra::util::String::Widen(pAwarded->username));
                    if (pAwarded->username == sUsername)
                        vmWinner.SetDisabled(true);
                }
            }

            rc_api_destroy_fetch_achievement_info_response(&response);

            ForceRedraw();
        }, nullptr);
    }

    rc_api_destroy_request(&api_request);
}

} // namespace viewmodels
} // namespace ui
} // namespace ra
