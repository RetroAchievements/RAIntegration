#include "GameAssets.hh"

#include "context/IDevKitContext.hh"
#include "context/IGameContext.hh"
#include "context/IRcClient.hh"

#include "data/models/LocalBadgesModel.hh"

#include "services/ILocalStorage.hh"
#include "services/ServiceLocator.hh"

#include "util/Log.hh"
#include "util/Strings.hh"

#include <rcheevos/src/client/rc_client_game.h>
#include <rcheevos/src/client/rc_client_internal.h>

namespace ra {
namespace data {
namespace models {

GameAssets::~GameAssets() noexcept
{
    DetachFromRuntime();
}

ra::data::models::AssetModelBase* GameAssets::FindAsset(ra::data::models::AssetType nType, uint32_t nId)
{
    for (auto& pAsset : *this)
    {
        if (pAsset.GetID() == nId && pAsset.GetType() == nType)
            return &pAsset;
    }

    return nullptr;
}

const ra::data::models::AssetModelBase* GameAssets::FindAsset(ra::data::models::AssetType nType, uint32_t nId) const
{
    for (const auto& pAsset : *this)
    {
        if (pAsset.GetID() == nId && pAsset.GetType() == nType)
            return &pAsset;
    }

    return nullptr;
}

ra::data::models::AssetCategory GameAssets::MostPublishedAssetCategory() const
{
    bool bHasLocalAssets = false;
    bool bHasUnpublishedAssets = false;

    for (const auto& pAsset : *this)
    {
        // we really only care about published achievements and
        // leaderboards. if a set only has published rich presence
        // or memory notes, don't consider it a published set.
        switch (pAsset.GetType())
        {
            case ra::data::models::AssetType::Achievement:
            case ra::data::models::AssetType::Leaderboard:
                break;

            default:
                continue;
        }

        switch (pAsset.GetCategory())
        {
            case ra::data::models::AssetCategory::Local:
                bHasLocalAssets = true;
                break;

            case ra::data::models::AssetCategory::Unpromoted:
                bHasUnpublishedAssets = true;
                break;

            default:
                // Core, Bonus, or something else that's been published
                return ra::data::models::AssetCategory::Promoted;
        }
    }

    if (bHasUnpublishedAssets)
        return ra::data::models::AssetCategory::Unpromoted;

    if (bHasLocalAssets)
        return ra::data::models::AssetCategory::Local;

    return ra::data::models::AssetCategory::None;
}

void GameAssets::OnModelValueChanged(gsl::index nIndex, const BoolModelProperty::ChangeArgs& args)
{
    if (args.Property == ra::data::models::AchievementModel::PauseOnResetProperty)
    {
        const auto nId = GetItemValue(nIndex, ra::data::models::AssetModelBase::IDProperty);

        if (!args.tNewValue) // no longer PauseOnReset, remove from watch list
            m_vPauseOnResetAchievementIds.erase(nId);
        else
            m_vPauseOnResetAchievementIds.insert(nId);
    }

    ra::data::DataModelCollection<ra::data::models::AssetModelBase>::OnModelValueChanged(nIndex, args);
}

void GameAssets::OnModelValueChanged(gsl::index nIndex, const IntModelProperty::ChangeArgs& args)
{
    if (args.Property == ra::data::models::LeaderboardModel::PauseOnResetProperty)
    {
        const auto nId = GetItemValue(nIndex, ra::data::models::AssetModelBase::IDProperty);

        if (args.tNewValue == 0) // no longer PauseOnReset, remove from watch list
            m_vPauseOnResetLeaderboardIds.erase(nId);
        else
            m_vPauseOnResetLeaderboardIds.insert(nId);
    }
    else if (args.Property == ra::data::models::LeaderboardModel::PauseOnTriggerProperty)
    {
        const auto nId = GetItemValue(nIndex, ra::data::models::AssetModelBase::IDProperty);

        if (args.tNewValue == 0) // no longer PauseOnTrigger, remove from watch list
            m_vPauseOnTriggerLeaderboardIds.erase(nId);
        else
            m_vPauseOnTriggerLeaderboardIds.insert(nId);
    }
    else if (args.Property == ra::data::models::AssetModelBase::SubsetIDProperty ||
             args.Property == ra::data::models::AssetModelBase::CategoryProperty)
    {
        if (m_pPublishedSubsets != nullptr) // assets previously sync'd, resync them
            SyncAssetsToRuntime();
    }

    ra::data::DataModelCollection<ra::data::models::AssetModelBase>::OnModelValueChanged(nIndex, args);
}

bool GameAssets::HasPauseOnXAssets() const noexcept
{
    return !m_vPauseOnResetAchievementIds.empty() ||
        !m_vPauseOnResetLeaderboardIds.empty() ||
        !m_vPauseOnTriggerLeaderboardIds.empty();
}

void GameAssets::GetPauseOnResetAchievements(std::vector<const ra::data::models::AchievementModel*>& vAchievements) const
{
    for (const auto nId : m_vPauseOnResetAchievementIds)
    {
        const auto* vmAchievement = FindAchievement(nId);
        if (vmAchievement != nullptr)
            vAchievements.push_back(vmAchievement);
    }
}

void GameAssets::GetPauseOnResetLeaderboards(std::vector<const ra::data::models::LeaderboardModel*>& vLeaderboards) const
{
    for (const auto nId : m_vPauseOnResetLeaderboardIds)
    {
        const auto* vmLeaderboard = FindLeaderboard(nId);
        if (vmLeaderboard != nullptr)
            vLeaderboards.push_back(vmLeaderboard);
    }
}

void GameAssets::GetPauseOnTriggerLeaderboards(std::vector<const ra::data::models::LeaderboardModel*>& vLeaderboards) const
{
    for (const auto nId : m_vPauseOnTriggerLeaderboardIds)
    {
        const auto* vmLeaderboard = FindLeaderboard(nId);
        if (vmLeaderboard != nullptr)
            vLeaderboards.push_back(vmLeaderboard);
    }
}

void GameAssets::OnBeforeItemRemoved(ModelBase& pModel)
{
    const auto* pAchievement = dynamic_cast<const ra::data::models::AchievementModel*>(&pModel);
    if (pAchievement)
    {
        if (ra::util::String::StartsWith(pAchievement->GetBadge(), L"local\\"))
        {
            auto* pLocalBadges = dynamic_cast<ra::data::models::LocalBadgesModel*>(FindAsset(ra::data::models::AssetType::LocalBadges, 0));
            if (pLocalBadges)
                pLocalBadges->RemoveReference(pAchievement->GetBadge(), pAchievement->IsBadgeCommitted());
        }

        if (pAchievement->IsPauseOnReset())
            m_vPauseOnResetAchievementIds.erase(pAchievement->GetID());
    }
    else
    {
        const auto* pLeaderboard = dynamic_cast<const ra::data::models::LeaderboardModel*>(&pModel);
        if (pLeaderboard)
        {
            if (pLeaderboard->GetPauseOnReset() != ra::data::models::LeaderboardModel::LeaderboardParts::None)
                m_vPauseOnResetLeaderboardIds.erase(pLeaderboard->GetID());
            if (pLeaderboard->GetPauseOnTrigger() != ra::data::models::LeaderboardModel::LeaderboardParts::None)
                m_vPauseOnTriggerLeaderboardIds.erase(pLeaderboard->GetID());
        }
    }

    ra::data::DataModelCollection<ra::data::models::AssetModelBase>::OnBeforeItemRemoved(pModel);
}

void GameAssets::OnItemsRemoved(const std::vector<gsl::index>& vDeletedIndices)
{
    if (m_pPublishedSubsets != nullptr) // assets previously sync'd, resync them
        SyncAssetsToRuntime();

    ra::data::DataModelCollection<ra::data::models::AssetModelBase>::OnItemsRemoved(vDeletedIndices);
}

void GameAssets::OnItemsAdded(const std::vector<gsl::index>& vNewIndices)
{
    if (m_pPublishedSubsets != nullptr) // assets previously sync'd, resync them
        SyncAssetsToRuntime();

    ra::data::DataModelCollection<ra::data::models::AssetModelBase>::OnItemsAdded(vNewIndices);
}

void GameAssets::ReloadAssets(const std::vector<ra::data::models::AssetModelBase*>& vAssetsToReload)
{
    if (AchievementSets().Count() == 0) // server assets haven't been loaded yet
        return;

    const auto nPrimarySubsetId = AchievementSets().GetItemAt(0)->GetID();

    auto* pRichPresence = dynamic_cast<ra::data::models::RichPresenceModel*>(FindAsset(ra::data::models::AssetType::RichPresence, 0));
    if (pRichPresence != nullptr)
        pRichPresence->ReloadRichPresenceScript();

    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::context::IGameContext>();
    auto& pLocalStorage = ra::services::ServiceLocator::GetMutable<ra::services::ILocalStorage>();
    auto pData = pLocalStorage.ReadText(ra::services::StorageItemType::UserAchievements, std::to_wstring(pGameContext.GameId()));
    if (pData == nullptr)
    {
        // no local file found. reset non-local items to their server state
        BeginUpdate();
        for (auto* pAsset : vAssetsToReload)
        {
            if (pAsset != nullptr && pAsset->GetCategory() != ra::data::models::AssetCategory::Local)
                pAsset->RestoreServerCheckpoint();
        }
        EndUpdate();

        return;
    }

    auto* pMemoryRegions = FindMemoryRegions();

    std::vector<ra::data::models::AssetModelBase*> vRemainingAssetsToReload(vAssetsToReload);
    const bool bReloadAll = vAssetsToReload.empty();
    if (bReloadAll)
    {
        // when reloading all, populate vRemainingAssetsToReload with all local assets
        // or modified assets so they'll be discarded if no longer in the local file
        for (auto& pAsset : *this)
        {
            if (pAsset.GetChanges() != ra::data::models::AssetChanges::None ||
                pAsset.GetCategory() == ra::data::models::AssetCategory::Local)
            {
                switch (pAsset.GetType())
                {
                    // ignore LocalBadges container
                    case ra::data::models::AssetType::LocalBadges:
                        continue;

                    // ignore RichPresence model (it's not actually stored in the XXX-User file)
                    case ra::data::models::AssetType::RichPresence:
                        continue;

                    // ignore MemoryNotes model (it's actually a collection of notes)
                    case ra::data::models::AssetType::MemoryNotes:
                        continue;

                    // ignore MemoryRegions model (it's actually a collection of regions)
                    case ra::data::models::AssetType::MemoryRegions:
                        continue;
                }

                vRemainingAssetsToReload.push_back(&pAsset);
            }
        }

        // memory regions are only refreshed when reloading all.
        // to prevent duplicate entries, clear out the existing ones.
        if (pMemoryRegions)
            pMemoryRegions->ResetCustomRegions();
    }

    std::string sLine;
    pData->GetLine(sLine); // version used to create the file
    pData->GetLine(sLine); // game title

    BeginUpdate();

    std::vector<ra::data::models::AssetModelBase*> vUnnumberedAssets;
    while (pData->GetLine(sLine))
    {
        ra::data::models::AssetType nType = ra::data::models::AssetType::None;
        unsigned nId = 0;
        unsigned nSubsetId = 0;

        ra::util::Tokenizer pTokenizer(sLine);
        switch (pTokenizer.PeekChar())
        {
            case '0': case '1': case '2': case '3': case '4':
            case '5': case '6': case '7': case '8': case '9':
                // achievements start with a number (no prefix)
                nType = ra::data::models::AssetType::Achievement;
                break;

            case 'L':
                nType = ra::data::models::AssetType::Leaderboard;
                pTokenizer.Consume('L');
                break;

            case 'N':
                nType = ra::data::models::AssetType::MemoryNotes;
                pTokenizer.Consume('N');
                break;

            case 'M':
                nType = ra::data::models::AssetType::MemoryRegions;
                pTokenizer.Consume('M');
                break;

            case 'B':
                if (pTokenizer.Match("BadgeDir=")) {
                    const auto pLastDirectory = pTokenizer.ReadTo('\n');
                    auto& pLocalBadges = ra::services::ServiceLocator::GetMutable<ra::context::IGameContext>().LocalBadges();
                    pLocalBadges.SetLastDirectory(ra::util::String::Widen(pLastDirectory));
                }
                break;

            default:
                continue;
        }

        nId = pTokenizer.ReadNumber();
        nSubsetId = pTokenizer.Consume('|') ? pTokenizer.ReadNumber() : nPrimarySubsetId;

        if (!pTokenizer.Consume(':'))
            continue;

        // find the asset to merge
        ra::data::models::AssetModelBase* pAsset = nullptr;
        if (nId != 0)
        {
            if (nId >= m_nNextLocalId)
                m_nNextLocalId = nId + 1;

            for (auto pIter = vRemainingAssetsToReload.begin(); pIter != vRemainingAssetsToReload.end(); ++pIter)
            {
                auto* pAssetToReset = *pIter;
                if (pAssetToReset != nullptr && pAssetToReset->GetID() == nId && pAssetToReset->GetType() == nType)
                {
                    pAsset = pAssetToReset;
                    vRemainingAssetsToReload.erase(pIter);
                    break;
                }
            }

            // when reloading all, if the asset wasn't modified it won't be in vRemainingAssetsToReload
            // but we still want to merge the item. see if it exists at all.
            if (!pAsset && bReloadAll && nId < FirstLocalId)
                pAsset = FindAsset(nType, nId);
        }

        if (pAsset)
        {
            // merge the data from the file
            pAsset->ResetLocalCheckpoint(pTokenizer);
        }
        else if (bReloadAll)
        {
            // non-existant item, only process it if reloading all
            switch (nType)
            {
                case ra::data::models::AssetType::Achievement:
                {
                    auto mAchievement = std::make_unique<ra::data::models::AchievementModel>();
                    mAchievement->SetID(nId);
                    mAchievement->SetCategory(ra::data::models::AssetCategory::Local);
                    mAchievement->CreateServerCheckpoint();

                    pAsset = &Append(std::move(mAchievement));
                    break;
                }

                case ra::data::models::AssetType::Leaderboard:
                {
                    auto mLeaderboard = std::make_unique<ra::data::models::LeaderboardModel>();
                    mLeaderboard->SetID(nId);
                    mLeaderboard->SetCategory(ra::data::models::AssetCategory::Local);
                    mLeaderboard->CreateServerCheckpoint();

                    pAsset = &Append(std::move(mLeaderboard));
                    break;
                }

                case ra::data::models::AssetType::MemoryNotes:
                    pAsset = FindMemoryNotes();
                    if (pAsset)
                        pAsset->Deserialize(pTokenizer);

                    continue;

                case ra::data::models::AssetType::MemoryRegions:
                    if (!pMemoryRegions)
                    {
                        auto pNewMemoryRegions = std::make_unique<ra::data::models::MemoryRegionsModel>();
                        pAsset = &Append(std::move(pNewMemoryRegions));
                        pMemoryRegions = dynamic_cast<ra::data::models::MemoryRegionsModel*>(pAsset);
                    }

                    pMemoryRegions->Deserialize(pTokenizer);
                    continue;
            }

            if (pAsset)
            {
                pAsset->DeserializeLocalCheckpoint(pTokenizer);

                if (nId == 0)
                    vUnnumberedAssets.push_back(pAsset);
            }
        }

        if (pAsset)
            pAsset->SetSubsetID(nSubsetId);
    }

    // assign IDs for any assets where one was not available
    for (auto* pAsset : vUnnumberedAssets)
    {
        if (pAsset != nullptr)
            pAsset->SetID(m_nNextLocalId++);
    }

    // any items still in the source list no longer exist in the file. if the item is on the server,
    // just reset to the server state. otherwise, delete the item.
    for (auto* pAsset : vRemainingAssetsToReload)
    {
        if (pAsset == nullptr)
            continue;

        if (pAsset->GetCategory() == ra::data::models::AssetCategory::Local)
        {
            for (gsl::index nIndex = gsl::narrow_cast<gsl::index>(Count()) - 1; nIndex >= 0; --nIndex)
            {
                if (GetItemAt(nIndex) == pAsset)
                {
                    RemoveAt(nIndex);
                    break;
                }
            }
        }
        else
        {
            pAsset->RestoreServerCheckpoint();
        }
    }

    EndUpdate();
}

void GameAssets::SaveAssets(const std::vector<ra::data::models::AssetModelBase*>& vAssetsToSave)
{
    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::context::IGameContext>();
    auto& pLocalStorage = ra::services::ServiceLocator::GetMutable<ra::services::ILocalStorage>();
    auto pData = pLocalStorage.WriteText(ra::services::StorageItemType::UserAchievements, std::to_wstring(pGameContext.GameId()));
    if (pData == nullptr)
    {
        RA_LOG_ERR("Failed to create user assets file");
        return;
    }

    const auto& pDevKitContext = ra::services::ServiceLocator::Get<ra::context::IDevKitContext>();
    pData->WriteLine(pDevKitContext.Version()); // version used to create the file

    uint32_t nPrimarySubsetId = 0;
    const auto* pPrimarySubset = AchievementSets().GetItemAt(0);
    if (pPrimarySubset == nullptr)
    {
        pData->WriteLine(pGameContext.GameTitle());
    }
    else
    {
        nPrimarySubsetId = pPrimarySubset->GetID();
        pData->WriteLine(pPrimarySubset->GetTitle());
    }

    const auto& sLastBadgeDirectory = pGameContext.LocalBadges().GetLastDirectory();
    if (!sLastBadgeDirectory.empty())
    {
        pData->Write("BadgeDir=");
        pData->WriteLine(sLastBadgeDirectory);
    }

    bool bHasDeleted = false;
    for (auto& pAsset : *this)
    {
        switch (pAsset.GetChanges())
        {
            case ra::data::models::AssetChanges::None:
                // non-modified committed items don't need to be serialized
                // ASSERT: unmodified local items should report as Unpublished
                continue;

            case ra::data::models::AssetChanges::Unpublished:
                // always write unpublished changes
                break;

            case ra::data::models::AssetChanges::Deleted:
                // never write deleted objects - we'll remove them after we update the file
                bHasDeleted = true;
                continue;

            default:
                // if the item is modified, check to see if it's selected
                bool bUpdate = vAssetsToSave.empty();
                if (!bUpdate)
                {
                    const auto nID = pAsset.GetID();
                    const auto nType = pAsset.GetType();
                    for (const auto& pScan : vAssetsToSave)
                    {
                        if (pScan->GetID() == nID && pScan->GetType() == nType)
                        {
                            bUpdate = true;
                            break;
                        }
                    }
                }

                // if it's selected for update, commit the changes before flushing
                if (bUpdate)
                {
                    pAsset.UpdateLocalCheckpoint();

                    // reverted back to committed state, no need to serialize
                    if (pAsset.GetChanges() == ra::data::models::AssetChanges::None)
                        continue;
                }
                else if (pAsset.GetCategory() != ra::data::models::AssetCategory::Local)
                {
                    // if there's no unpublished changes and the item is not selected, ignore it
                    if (!pAsset.HasUnpublishedChanges())
                        continue;
                }
                else if (pAsset.GetChanges() == ra::data::models::AssetChanges::New)
                {
                    // unselected new item has no local state to maintain
                    continue;
                }
                break;
        }

        // serialize the item
        switch (pAsset.GetType())
        {
            case ra::data::models::AssetType::Achievement:
                break;

            case ra::data::models::AssetType::Leaderboard:
                pData->Write("L");
                break;

            case ra::data::models::AssetType::MemoryNotes:
                pData->Write("N");
                break;

            case ra::data::models::AssetType::MemoryRegions:
                pData->Write("M");
                break;

            case ra::data::models::AssetType::RichPresence:
                continue;
        }

        pData->Write(std::to_string(pAsset.GetID()));

        const auto nSubsetId = pAsset.GetSubsetID();
        if (nSubsetId > 0 && nSubsetId != nPrimarySubsetId)
        {
            pData->Write("|");
            pData->Write(std::to_string(nSubsetId));
        }

        pAsset.Serialize(*pData);
        pData->WriteLine();
    }

    RA_LOG_INFO("Wrote user assets file");

    if (bHasDeleted)
    {
        for (gsl::index nIndex = gsl::narrow_cast<gsl::index>(Count()) - 1; nIndex >= 0; --nIndex)
        {
            auto* pItem = GetItemAt(nIndex);
            if (pItem != nullptr && pItem->GetChanges() == ra::data::models::AssetChanges::Deleted)
                RemoveAt(nIndex);
        }
    }
}

void GameAssets::AddAchievementSet(uint32_t nId, uint32_t nGameId, const std::wstring& sTitle, AchievementSetType nType)
{
    auto vmAchievementSet = std::make_unique<AchievementSetModel>();
    vmAchievementSet->Initialize(nId, nGameId, sTitle, nType);
    m_vAchievementSets.Append(std::move(vmAchievementSet));

    // core subset should always be first
    if (nType == AchievementSetType::Core)
        m_vAchievementSets.MoveItem(m_vAchievementSets.Count() - 1, 0);
}

void GameAssets::SyncAssetsToRuntime()
{
    auto* pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>().GetClient();
    if (!pClient->game || !pClient->game->subsets)
        return;

    const bool bIsInitializing = (m_pPublishedSubsets == nullptr);
    if (bIsInitializing)
    {
        rc_mutex_lock(&pClient->state.mutex);
        m_pPublishedSubsets = pClient->game->subsets;
        rc_mutex_unlock(&pClient->state.mutex);
    }

    for (auto& pAchievementSet : m_vAchievementSets)
    {
        const auto nSubsetId = pAchievementSet.GetID();
        for (auto* pSubset = m_pPublishedSubsets; pSubset; pSubset = pSubset->next)
        {
            if (pSubset->public_.id == nSubsetId)
            {
                pAchievementSet.SyncToRuntime(*pSubset, *this);
                break;
            }
        }
    }

    if (bIsInitializing)
    {
        rc_mutex_lock(&pClient->state.mutex);
        GSL_SUPPRESS_F23 rc_client_subset_info_t** pNextSubset = &pClient->game->subsets;

        for (auto& pAchievementSet : m_vAchievementSets)
        {
            *pNextSubset = pAchievementSet.GetPublishedSubsetInfo();
            Expects(*pNextSubset != nullptr);
            pNextSubset = &(*pNextSubset)->next;

            *pNextSubset = pAchievementSet.GetLocalSubsetInfo();
            Expects(*pNextSubset != nullptr);
            pNextSubset = &(*pNextSubset)->next;
        }

        *pNextSubset = nullptr;
        rc_mutex_unlock(&pClient->state.mutex);
    }
}

void GameAssets::DetachFromRuntime() noexcept
{
    if (ra::services::ServiceLocator::Exists<ra::context::IRcClient>())
    {
        GSL_SUPPRESS_F6 auto* pClient = ra::services::ServiceLocator::Get<ra::context::IRcClient>().GetClient();
        if (pClient && pClient->game)
        {
            // Detach from the runtime.
            // We're about to destroy all the models so any injected data wil be invalid.

            // AchievementSetModels will replace the published subsets. If we haven't replaced
            // them yet (m_pPublishedSubsets == nullptr), don't null out the published value.
            if (m_pPublishedSubsets != nullptr)
                pClient->game->subsets = m_pPublishedSubsets;

            // RichPresenceModel will load itself into the game's runtime.
            pClient->game->runtime.richpresence = nullptr;
            for (auto& pAsset : *this)
            {
                const auto* pRichPresence = dynamic_cast<const ra::data::models::RichPresenceModel*>(&pAsset);
                if (pRichPresence != nullptr)
                {
                    GSL_SUPPRESS_TYPE3 pClient->game->runtime.richpresence =
                        const_cast<struct rc_runtime_richpresence_t*>(pRichPresence->GetPublishedRuntimeDefinition());
                    break;
                }
            }

            // All other models are managed through the subsets.
        }
    }

    m_pPublishedSubsets = nullptr;
}

} // namespace models
} // namespace data
} // namespace ra
