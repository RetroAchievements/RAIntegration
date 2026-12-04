#include "CppUnitTest.h"

#include "ui\viewmodels\OverlayLeaderboardsPageViewModel.hh"

#include "tests\devkit\context\mocks\MockRcClient.hh"
#include "tests\devkit\context\mocks\MockUserContext.hh"
#include "tests\devkit\services\mocks\MockThreadPool.hh"
#include "tests\devkit\ui\mocks\MockImageRepository.hh"
#include "tests\mocks\MockAchievementRuntime.hh"
#include "tests\mocks\MockGameContext.hh"
#include "tests\mocks\MockOverlayManager.hh"
#include "tests\mocks\MockServer.hh"
#include "tests\mocks\MockWindowManager.hh"
#include "tests\RA_UnitTestHelpers.h"

#include <rcheevos\src\client\rc_client_game.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace ra {
namespace ui {
namespace viewmodels {
namespace tests {

TEST_CLASS(OverlayLeaderboardsPageViewModel_Tests)
{
private:
    class OverlayLeaderboardsPageViewModelHarness : public OverlayLeaderboardsPageViewModel
    {
    public:
        ra::api::mocks::MockServer mockServer;
        ra::context::mocks::MockRcClient mockRcClient;
        ra::context::mocks::MockUserContext mockUserContext;
        ra::data::context::mocks::MockGameContext mockGameContext;
        ra::services::mocks::MockAchievementRuntime mockAchievementRuntime;
        ra::services::mocks::MockThreadPool mockThreadPool;
        ra::ui::mocks::MockImageRepository mockImageRepository;
        ra::ui::viewmodels::mocks::MockOverlayManager mockOverlayManager;
        ra::ui::viewmodels::mocks::MockWindowManager mockWindowManager;

        OverlayLeaderboardsPageViewModelHarness() noexcept
        {
            GSL_SUPPRESS_F6 mockGameContext.SetGameTitle(L"Game Title");
        }

        ItemViewModel* GetItem(gsl::index nIndex) { return m_vItems.GetItemAt(nIndex); }

        void TestFetchItemDetail(gsl::index nIndex)
        {
            auto* pItem = GetItem(nIndex);
            Expects(pItem != nullptr);
            OverlayLeaderboardsPageViewModel::FetchItemDetail(*pItem);
        }

        ViewModelCollection<ItemViewModel>* GetRanks(ra::LeaderboardID nId)
        {
            const auto pIter = m_vLeaderboardRanks.find(nId);
            if (pIter != m_vLeaderboardRanks.end())
                return &pIter->second;

            return nullptr;
        }

        void SetAssetFilter(ra::ui::viewmodels::AssetListViewModel::CategoryFilter nCategory)
        {
            auto& pAssetList = ra::services::ServiceLocator::GetMutable<ra::ui::viewmodels::WindowManager>().AssetList;
            pAssetList.SetAssetTypeFilter(ra::data::models::AssetType::Leaderboard);
            pAssetList.SetCategoryFilter(nCategory);
        }

        void AssertHeader(gsl::index nIndex, const std::wstring& sExpectedLabel)
        {
            const auto* pItem = GetItem(nIndex);
            Expects(pItem != nullptr);
            Assert::IsTrue(pItem->IsHeader());
            Assert::AreEqual(sExpectedLabel, pItem->GetLabel());
            Assert::IsFalse(pItem->IsDisabled());
        }

        void AssertLeaderboard(gsl::index nIndex,
                               const rc_client_leaderboard_info_t* pLeaderboard,
                               const std::wstring& sTrackerValue = L"")
        {
            const auto* pItem = GetItem(nIndex);
            Expects(pItem != nullptr);
            Assert::IsFalse(pItem->IsHeader());
            Assert::AreEqual(pLeaderboard->public_.id, static_cast<uint32_t>(pItem->GetId()));

            Assert::AreEqual(ra::util::String::Widen(pLeaderboard->public_.title), pItem->GetLabel());
            Assert::AreEqual(ra::util::String::Widen(pLeaderboard->public_.description), pItem->GetDetail());
            Assert::AreEqual(sTrackerValue, pItem->GetProgressString());
            if (sTrackerValue.empty())
                Assert::AreEqual(0.0f, pItem->GetProgressPercentage());
            else
                Assert::AreEqual(-1.0f, pItem->GetProgressPercentage());
        }
    };

public:
    TEST_METHOD(TestRefreshNoLeaderboards)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"No leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());
        Assert::IsNull(leaderboardsPage.GetItem(0));
    }

    TEST_METHOD(TestRefreshLeaderboards)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(2);

        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"2 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd2);
    }

    TEST_METHOD(TestRefreshPromotedOnly)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        // only 1 and 3 will be visible - 2 is not promoted, and filtered out by asset list
        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
                      leaderboardsPage.mockAchievementRuntime.MockLocalLeaderboard(2);
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"2 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd3);
        Assert::IsNull(leaderboardsPage.GetItem(3));
    }

    TEST_METHOD(TestRefreshPromotedAndLocal)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLocalLeaderboard(2);
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetAssetFilter(ra::ui::viewmodels::AssetListViewModel::CategoryFilter::Local);
        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"3 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Game Title - Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd3);
        leaderboardsPage.AssertHeader(3, L"Local - Inactive");
        leaderboardsPage.AssertLeaderboard(4, pLbd2);
        Assert::IsNull(leaderboardsPage.GetItem(5));
    }

    TEST_METHOD(TestRefreshWithHidden)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        // only 1 and 3 will be visible - 2 is hidden
        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLocalLeaderboard(2);
        pLbd2->hidden = 1;
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"2 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd3);
        Assert::IsNull(leaderboardsPage.GetItem(3));
    }

    TEST_METHOD(TestRefreshWithActive)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(2);
        pLbd2->public_.state = RC_CLIENT_LEADERBOARD_STATE_TRACKING;
        pLbd2->public_.tracker_value = "1:23.00";
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"3 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Active");
        leaderboardsPage.AssertLeaderboard(1, pLbd2, L"1:23.00");
        leaderboardsPage.AssertHeader(2, L"Inactive");
        leaderboardsPage.AssertLeaderboard(3, pLbd1);
        leaderboardsPage.AssertLeaderboard(4, pLbd3);
        Assert::IsNull(leaderboardsPage.GetItem(5));
    }

    TEST_METHOD(TestRefreshWithHiddenActive)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        // only 1 and 3 will be visible - 2 is hidden (TODO: should it be?)
        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(2);
        pLbd2->hidden = 1;
        pLbd2->public_.state = RC_CLIENT_LEADERBOARD_STATE_TRACKING;
        pLbd2->public_.tracker_value = "1:23.00";
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"2 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd3);
        Assert::IsNull(leaderboardsPage.GetItem(3));
    }

    TEST_METHOD(TestRefreshWithDisabled)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();

        auto* pLbd1 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        auto* pLbd2 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(2);
        pLbd2->public_.state = RC_CLIENT_LEADERBOARD_STATE_DISABLED;
        auto* pLbd3 = leaderboardsPage.mockAchievementRuntime.MockLeaderboard(3);

        leaderboardsPage.SetAssetFilter(ra::ui::viewmodels::AssetListViewModel::CategoryFilter::Local);
        leaderboardsPage.SetCanCollapseHeaders(false);
        leaderboardsPage.Refresh();

        Assert::AreEqual(std::wstring(L"Game Title"), leaderboardsPage.GetTitle());
        Assert::AreEqual(std::wstring(L"3 leaderboards present"), leaderboardsPage.GetSubTitle());
        Assert::AreEqual(std::wstring(), leaderboardsPage.GetTitleDetail());

        leaderboardsPage.AssertHeader(0, L"Inactive");
        leaderboardsPage.AssertLeaderboard(1, pLbd1);
        leaderboardsPage.AssertLeaderboard(2, pLbd3);
        leaderboardsPage.AssertHeader(3, L"Unsupported");
        leaderboardsPage.AssertLeaderboard(4, pLbd2);
        Assert::IsNull(leaderboardsPage.GetItem(5));
    }

    TEST_METHOD(TestFetchItemDetail)
    {
        OverlayLeaderboardsPageViewModelHarness leaderboardsPage;
        leaderboardsPage.mockAchievementRuntime.MockGame();
        leaderboardsPage.mockAchievementRuntime.MockLeaderboard(1);
        leaderboardsPage.mockUserContext.Initialize("user2", "User2", "ApiToken");

        leaderboardsPage.Refresh();
        leaderboardsPage.TestFetchItemDetail(1);

        // Before server response
        auto* pDetail = leaderboardsPage.GetRanks(1);
        Expects(pDetail != nullptr);
        Assert::AreEqual({ 0U }, pDetail->Count());

        // Make server response
        leaderboardsPage.mockRcClient.MockResponse("r=lbinfo&i=1&u=user2&c=11",
            "{\"Success\":true,\"LeaderboardData\":{"
                "\"LBID\":1,\"GameID\":2,\"LowerIsBetter\":1,\"LBTitle\":\"Title\","
                "\"LBDesc\":\"Desc\",\"LBFormat\":\"SCORE\",\"LBMem\":\"\",\"LBAuthor\":\"User4\","
                "\"LBCreated\":\"2013-10-20 22:12:21\",\"LBUpdated\":\"2021-06-04 08:18:19\","
                "\"TotalEntries\":3,"
                "\"Entries\":["
                    "{\"User\":\"User1\",\"Score\":1234,\"Rank\":1,\"Index\":1,\"DateSubmitted\":123456789},"
                    "{\"User\":\"User3\",\"Score\":1234,\"Rank\":1,\"Index\":2,\"DateSubmitted\":123456789},"
                    "{\"User\":\"User2\",\"Score\":6789,\"Rank\":3,\"Index\":3,\"DateSubmitted\":123456789}"
                "]"
            "}}");

        // After server response
        pDetail = leaderboardsPage.GetRanks(1);
        Expects(pDetail != nullptr);

        Assert::AreEqual({ 3U }, pDetail->Count());
        auto* pItem = pDetail->GetItemAt(0);
        Expects(pItem != nullptr);
        Assert::AreEqual(1, pItem->GetId());
        Assert::AreEqual(std::wstring(L"User1"), pItem->GetLabel());
        Assert::AreEqual(std::wstring(L"001234"), pItem->GetDetail());
        Assert::IsFalse(pItem->IsDisabled());

        pItem = pDetail->GetItemAt(1);
        Expects(pItem != nullptr);
        Assert::AreEqual(1, pItem->GetId());
        Assert::AreEqual(std::wstring(L"User3"), pItem->GetLabel());
        Assert::AreEqual(std::wstring(L"001234"), pItem->GetDetail());
        Assert::IsFalse(pItem->IsDisabled());

        pItem = pDetail->GetItemAt(2);
        Expects(pItem != nullptr);
        Assert::AreEqual(3, pItem->GetId());
        Assert::AreEqual(std::wstring(L"User2"), pItem->GetLabel());
        Assert::AreEqual(std::wstring(L"006789"), pItem->GetDetail());
        Assert::IsTrue(pItem->IsDisabled()); // current user should be highlighted
    }
};

} // namespace tests
} // namespace viewmodels
} // namespace ui
} // namespace ra
