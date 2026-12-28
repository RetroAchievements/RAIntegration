#include "CppUnitTest.h"

#include "ui\viewmodels\AssetUploadViewModel.hh"
#include "ui\viewmodels\MessageBoxViewModel.hh"

#include "data\models\AchievementModel.hh"
#include "data\models\GameAssets.hh"
#include "data\models\LeaderboardModel.hh"

#include "tests\ui\UIAsserts.hh"
#include "tests\devkit\context\mocks\MockEmulatorMemoryContext.hh"
#include "tests\devkit\context\mocks\MockRcClient.hh"
#include "tests\devkit\context\mocks\MockUserContext.hh"
#include "tests\devkit\services\mocks\MockFileSystem.hh"
#include "tests\devkit\services\mocks\MockLocalStorage.hh"
#include "tests\devkit\services\mocks\MockThreadPool.hh"
#include "tests\devkit\testutil\AssetAsserts.hh"
#include "tests\devkit\testutil\ValueAsserts.hh"
#include "tests\devkit\ui\mocks\MockImageRepository.hh"
#include "tests\mocks\MockAchievementRuntime.hh"
#include "tests\mocks\MockDesktop.hh"
#include "tests\mocks\MockGameContext.hh"
#include "tests\mocks\MockHttpRequester.hh"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace ra {
namespace ui {
namespace viewmodels {
namespace tests {

using ra::data::models::AchievementModel;
using ra::data::models::AssetCategory;
using ra::data::models::AssetChanges;
using ra::data::models::LeaderboardModel;

TEST_CLASS(AssetUploadViewModel_Tests)
{
private:
    class AssetUploadViewModelHarness : public AssetUploadViewModel
    {
    public:
        AssetUploadViewModelHarness() noexcept
        {
            GSL_SUPPRESS_F6 mockGameContext.SetGameId(GameId);
            GSL_SUPPRESS_F6 mockUserContext.Initialize("User", "APITOKEN");
        }

        static constexpr unsigned GameId = 22U;

        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        ra::context::mocks::MockRcClient mockRcClient;
        ra::context::mocks::MockUserContext mockUserContext;
        ra::data::context::mocks::MockGameContext mockGameContext;
        ra::services::mocks::MockFileSystem mockFileSystem;
        ra::services::mocks::MockHttpRequester mockHttpRequester;
        ra::services::mocks::MockThreadPool mockThreadPool;
        ra::ui::mocks::MockImageRepository mockImageRepository;
        ra::ui::mocks::MockDesktop mockDesktop;

        void DoUpload(int nExpectedProgress = 100)
        {
            Assert::AreEqual(std::wstring(), GetMessage());
            Assert::AreEqual(0, GetProgress());
            Assert::AreEqual({ 0U }, mockThreadPool.PendingTasks());

            // setting visible starts the task threads
            SetIsVisible(true);
            Assert::AreEqual(DialogResult::None, GetDialogResult());

            Assert::AreEqual(ra::util::String::Printf(L"Uploading %d items...", TaskCount()), GetMessage());
            Assert::AreEqual(0, GetProgress());

            // "run" the background thread - all pending tasks will be processed in one worker because the threads are virtual
            Assert::AreNotEqual({ 0U }, mockThreadPool.PendingTasks());
            mockThreadPool.ExecuteNextTask();

            // clean up any other workers that were spawned
            for (size_t i = mockThreadPool.PendingTasks(); i > 0; --i)
                mockThreadPool.ExecuteNextTask();

            // expect all tasks to have been processed
            Assert::AreEqual(nExpectedProgress, GetProgress());

            // dialog should automatically close once all tasks are completed
            if (nExpectedProgress == 100)
                Assert::AreEqual(DialogResult::OK, GetDialogResult());
            else
                Assert::AreEqual(DialogResult::Cancel, GetDialogResult());

            // simulate the hiding - tasks should not restart
            SetIsVisible(false);
            Assert::AreEqual({ 0U }, mockThreadPool.PendingTasks());

        }

        AchievementModel& AddAchievement(AssetCategory nCategory, unsigned nPoints, const std::wstring& sTitle,
            const std::wstring& sDescription, const std::wstring& sBadge, const std::string& sTrigger)
        {
            auto vmAchievement = std::make_unique<AchievementModel>();
            if (nCategory == AssetCategory::Local)
            {
                vmAchievement->SetID(gsl::narrow_cast<unsigned>(m_pAssets.Count()) + ra::data::models::GameAssets::FirstLocalId);
                vmAchievement->CreateServerCheckpoint();
            }
            else
            {
                vmAchievement->SetID(gsl::narrow_cast<unsigned>(m_pAssets.Count()) + 1);
            }

            vmAchievement->SetCategory(nCategory);
            vmAchievement->SetDescription(sDescription);
            vmAchievement->SetPoints(nPoints);
            vmAchievement->SetBadge(sBadge);
            vmAchievement->SetTrigger(sTrigger);

            if (nCategory != AssetCategory::Local)
                vmAchievement->CreateServerCheckpoint();

            // set name after creating the server checkpoint so the model appears Unpublished
            vmAchievement->SetName(sTitle);

            vmAchievement->CreateLocalCheckpoint();

            return dynamic_cast<AchievementModel&>(m_pAssets.Append(std::move(vmAchievement)));
        }

        LeaderboardModel& AddLeaderboard(AssetCategory nCategory, const std::wstring& sTitle,
            const std::wstring& sDescription, const std::string& sStartTrigger, const std::string& sSubmitTrigger,
            const std::string& sCancelTrigger, const std::string& sValueDefinition, ra::data::Value::Format nFormat)
        {
            auto vmLeaderboard = std::make_unique<LeaderboardModel>();
            if (nCategory == AssetCategory::Local)
            {
                vmLeaderboard->SetID(gsl::narrow_cast<unsigned>(m_pAssets.Count()) + ra::data::models::GameAssets::FirstLocalId);
                vmLeaderboard->CreateServerCheckpoint();
            }
            else
            {
                vmLeaderboard->SetID(gsl::narrow_cast<unsigned>(m_pAssets.Count()) + 1);
            }

            vmLeaderboard->SetCategory(nCategory);
            vmLeaderboard->SetName(sTitle);
            vmLeaderboard->SetDescription(sDescription);
            vmLeaderboard->SetStartTrigger(sStartTrigger);
            vmLeaderboard->SetSubmitTrigger(sSubmitTrigger);
            vmLeaderboard->SetCancelTrigger(sCancelTrigger);
            vmLeaderboard->SetValueDefinition(sValueDefinition);
            vmLeaderboard->SetValueFormat(nFormat);

            if (nCategory != AssetCategory::Local)
                vmLeaderboard->CreateServerCheckpoint();

            vmLeaderboard->CreateLocalCheckpoint();

            return dynamic_cast<LeaderboardModel&>(m_pAssets.Append(std::move(vmLeaderboard)));
        }

        ra::data::models::RichPresenceModel& RichPresence()
        {
            auto* pRichPresence = m_pAssets.FindRichPresence();
            if (pRichPresence == nullptr)
            {
                auto pNewRichPresence = std::make_unique<ra::data::models::RichPresenceModel>();
                pNewRichPresence->SetScript("Display:\nTest\n");
                pNewRichPresence->CreateServerCheckpoint();
                pNewRichPresence->CreateLocalCheckpoint();
                m_pAssets.Append(std::move(pNewRichPresence));
                pRichPresence = m_pAssets.FindRichPresence();
            }

            return *pRichPresence;
        }

        ra::data::models::MemoryNotesModel& MemoryNotes()
        {
            auto* pNotes = m_pAssets.FindMemoryNotes();
            if (pNotes == nullptr)
            {
                auto pMemoryNotes = std::make_unique<ra::data::models::MemoryNotesModel>();
                m_pAssets.Append(std::move(pMemoryNotes));
                pNotes = m_pAssets.FindMemoryNotes();
            }

            return *pNotes;
        }

        void AssertSuccess(int nItems)
        {
            bool bDialogSeen = false;
            mockDesktop.ResetExpectedWindows();
            mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bDialogSeen, nItems](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
            {
                bDialogSeen = true;

                Assert::AreEqual(std::wstring(L"Publish succeeded."), vmMessageBox.GetHeader());

                const auto sMessage = ra::util::String::Printf(L"%d items successfully uploaded.", nItems);
                Assert::AreEqual(sMessage, vmMessageBox.GetMessage());

                return DialogResult::OK;
            });

            ShowResults();

            Assert::IsTrue(bDialogSeen);
        }

        void AssertFailed(int nSuccessfulItems, int nFailedItems, const std::wstring& sFailedDetail)
        {
            bool bDialogSeen = false;
            const auto sMessage = ra::util::String::Printf(L"%d items successfully uploaded.\n\n%d items failed:\n%s", nSuccessfulItems, nFailedItems, sFailedDetail);

            mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bDialogSeen, &sMessage](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
            {
                bDialogSeen = true;

                Assert::AreEqual(std::wstring(L"Publish failed."), vmMessageBox.GetHeader());
                Assert::AreEqual(sMessage, vmMessageBox.GetMessage());

                return DialogResult::OK;
            });

            ShowResults();

            Assert::IsTrue(bDialogSeen);
        }

        void AssertAbort(int nSuccessfulItems, int nFailedItems, const std::wstring& sFailedDetail)
        {
            bool bDialogSeen = false;
            auto sMessage = ra::util::String::Printf(L"%d items successfully uploaded.", nSuccessfulItems);
            if (nFailedItems)
                sMessage += ra::util::String::Printf(L"\n\n%d items failed:\n%s", nFailedItems, sFailedDetail);

            mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bDialogSeen, &sMessage](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
            {
                bDialogSeen = true;

                Assert::AreEqual(std::wstring(L"Publish canceled."), vmMessageBox.GetHeader());
                Assert::AreEqual(sMessage, vmMessageBox.GetMessage());

                return DialogResult::OK;
            });

            ShowResults();

            Assert::IsTrue(bDialogSeen);
        }

    private:
        ra::data::models::GameAssets m_pAssets;
    };

public:
    TEST_METHOD(TestSingleUnpromotedAchievement)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Unpromoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=5&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSinglePromotedAchievement)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSinglePromotedAchievementMissable)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        pAchievement.SetAchievementType(ra::data::models::AchievementType::Missable);
        pAchievement.UpdateLocalCheckpoint();
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=missable&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleLocalAchievement)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Local, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=5&b=12345&x=&h=31d3167280796e02e030fa76d0c4634c",
            "{\"Success\":\"true\",\"AchievementID\":7716}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // published local achievement should be changed to unpromoted and have it's ID updated
        Assert::AreEqual(AssetCategory::Unpromoted, pAchievement.GetCategory());
        Assert::AreEqual(7716U, pAchievement.GetID());
        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleLocalAchievementSubset)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockGameContext.SetGameId(11U);
        vmUpload.mockGameContext.Assets().AddAchievementSet(22, 33, L"Subset", ra::data::models::AchievementSetType::Bonus);

        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Local, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        pAchievement.SetSubsetID(22U);
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({1U}, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&g=33&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=5&b=12345&x=&h=31d3167280796e02e030fa76d0c4634c",
            "{\"Success\":\"true\",\"AchievementID\":7716}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // published local achievement should be changed to unpromoted and have it's ID updated
        Assert::AreEqual(AssetCategory::Unpromoted, pAchievement.GetCategory());
        Assert::AreEqual(7716U, pAchievement.GetID());
        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSinglePromotedAchievementError)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":false,\"Status\":403,\"Code\":\"access_denied\",\"Error\":\"You must be a developer to modify promoted achievements!\"}", 403
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.AssertFailed(0, 1, L"* Title1: You must be a developer to modify promoted achievements!");
    }

    TEST_METHOD(TestSinglePromotedAchievementApiErrorTrigger)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement =
            vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        pAchievement.UpdateServerCheckpoint();
        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());

        pAchievement.SetTrigger(""); // trigger is a required field at the API level
        pAchievement.UpdateLocalCheckpoint();
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({1U}, vmUpload.TaskCount());

        // No need to queue an API response. Error will be handled constructing the request.

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.AssertFailed(0, 1, L"* Title1: At least one condition is required");

        // This simulates the failure code in AssetListViewModel::Publish. The test can't be in
        // AssetListViewModel_Tests, because AssetListViewModel_Tests overrides Publish to avoid
        // using the AssetUploadViewModel.
        pAchievement.RestoreLocalCheckpoint();
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());
    }

    TEST_METHOD(TestSinglePromotedAchievementApiErrorDescription)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = // description is a required field at the API level
            vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({1U}, vmUpload.TaskCount());

        // No need to queue an API response. Error will be handled constructing the request.

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.AssertFailed(0, 1, L"* Title1: Description is required");
    }

    TEST_METHOD(TestMultiplePromotedAchievements)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"12345", "0xH1234=1");
        auto& pAchievement3 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title3", L"Desc3", L"12345", "0xH1234=1");
        auto& pAchievement4 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title4", L"Desc4", L"12345", "0xH1234=1");
        auto& pAchievement5 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title5", L"Desc5", L"12345", "0xH1234=1");
        auto& pAchievement6 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title6", L"Desc6", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement6.GetChanges());

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        vmUpload.QueueAsset(pAchievement3);
        vmUpload.QueueAsset(pAchievement4);
        vmUpload.QueueAsset(pAchievement5);
        vmUpload.QueueAsset(pAchievement6);
        Assert::AreEqual({ 6U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=3&g=22&n=Title3&d=Desc3&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=1192f4a78edbacb36ad420093e44d8b0",
            "{\"Success\":\"true\",\"AchievementID\":3}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=4&g=22&n=Title4&d=Desc4&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=92121d61f61f6a28726ae8e4a63d6ffb",
            "{\"Success\":\"true\",\"AchievementID\":4}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=5&g=22&n=Title5&d=Desc5&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=e07e2b91b917f8e8f1ace71fea486acc",
            "{\"Success\":\"true\",\"AchievementID\":5}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=6&g=22&n=Title6&d=Desc6&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=cea22fba8482aa0701759d8a33b44e15",
            "{\"Success\":\"true\",\"AchievementID\":6}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement6.GetChanges());

        vmUpload.AssertSuccess(6);
    }

    TEST_METHOD(TestMultiplePromotedAchievementsPartialFailure)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"12345", "0xH1234=1");
        auto& pAchievement3 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title3", L"Desc3", L"12345", "0xH1234=1");
        auto& pAchievement4 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title4", L"Desc4", L"12345", "0xH1234=1");
        auto& pAchievement5 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title5", L"Desc5", L"12345", "0xH1234=1");
        auto& pAchievement6 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title6", L"Desc6", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement6.GetChanges());

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        vmUpload.QueueAsset(pAchievement3);
        vmUpload.QueueAsset(pAchievement4);
        vmUpload.QueueAsset(pAchievement5);
        vmUpload.QueueAsset(pAchievement6);
        Assert::AreEqual({ 6U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=3&g=22&n=Title3&d=Desc3&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=1192f4a78edbacb36ad420093e44d8b0",
            "{\"Success\":\"true\",\"AchievementID\":3}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=4&g=22&n=Title4&d=Desc4&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=92121d61f61f6a28726ae8e4a63d6ffb",
            "{\"Success\":false,\"Status\":404,\"Code\":\"not_found\",\"Error\":\"Not Found\"}", 404
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=5&g=22&n=Title5&d=Desc5&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=e07e2b91b917f8e8f1ace71fea486acc",
            "{\"Success\":\"true\",\"AchievementID\":5}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=6&g=22&n=Title6&d=Desc6&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=cea22fba8482aa0701759d8a33b44e15",
            "{\"Success\":\"true\",\"AchievementID\":6}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement6.GetChanges());

        vmUpload.AssertFailed(5, 1, L"* Title4: Not Found");
    }

    TEST_METHOD(TestMultiplePromotedAchievementsAborted)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"12345", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"12345", "0xH1234=1");
        auto& pAchievement3 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title3", L"Desc3", L"12345", "0xH1234=1");
        auto& pAchievement4 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title4", L"Desc4", L"12345", "0xH1234=1");
        auto& pAchievement5 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title5", L"Desc5", L"12345", "0xH1234=1");
        auto& pAchievement6 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title6", L"Desc6", L"12345", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement6.GetChanges());

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        vmUpload.QueueAsset(pAchievement3);
        vmUpload.QueueAsset(pAchievement4);
        vmUpload.QueueAsset(pAchievement5);
        vmUpload.QueueAsset(pAchievement6);
        Assert::AreEqual({ 6U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=3&g=22&n=Title3&d=Desc3&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=1192f4a78edbacb36ad420093e44d8b0",
            "{\"Success\":\"true\",\"AchievementID\":3}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=4&g=22&n=Title4&d=Desc4&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=92121d61f61f6a28726ae8e4a63d6ffb",
            "{\"Success\":\"true\",\"AchievementID\":4}"
        );
        vmUpload.mockRcClient.OnBeforeResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=4&g=22&n=Title4&d=Desc4&m=0xH1234%3d1&z=5&f=3&b=12345&x=&h=92121d61f61f6a28726ae8e4a63d6ffb",
            [&vmUpload]() {
                vmUpload.SetDialogResult(ra::ui::DialogResult::Cancel);
            }
        );

        vmUpload.DoUpload(50); // fourth item will complete, but isn't tallied

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement3.GetChanges());
        Assert::AreEqual(AssetChanges::None, pAchievement4.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement5.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement6.GetChanges());

        vmUpload.AssertAbort(4, 0, L"");
    }

    TEST_METHOD(TestSinglePromotedAchievementWithImage)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement.GetChanges());

        vmUpload.QueueAsset(pAchievement);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");

        bool bImageUploaded = false;
        vmUpload.mockHttpRequester.SetResponseHandler([&bImageUploaded](const ra::services::Http::Request& pRequest)
        {
            bImageUploaded = true;

            Assert::AreEqual(std::string(
                "-----------------------------41184676334\r\n"
                "Content-Disposition: form-data; name=\"u\"\r\n"
                "\r\n"
                "User\r\n"
                "-----------------------------41184676334\r\n"
                "Content-Disposition: form-data; name=\"t\"\r\n"
                "\r\n"
                "APITOKEN\r\n"
                "-----------------------------41184676334\r\n"
                "Content-Disposition: form-data; name=\"file\"; filename=\"uploadbadgeimage.png\"\r\n"
                "Content-Type: image/png\r\n"
                "\r\n"
                "PNG\r\n"
                "-----------------------------41184676334--\r\n"), pRequest.GetPostData());

            return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                "{\"Success\":true,\"Response\":{\"BadgeIter\":\"76543\"}}");
        });

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::IsTrue(bImageUploaded);
        Assert::AreEqual(AssetChanges::None, pAchievement.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement.GetBadge());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithImages)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\22222.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");
        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\22222.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            const auto nBadgeId = nImagesUploaded == 1 ? 76543 : 55555;

            return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                ra::util::String::Printf("{\"Success\":true,\"Response\":{\"BadgeIter\":\"%d\"}}", nBadgeId));
        });

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=55555&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(2, nImagesUploaded);
        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement1.GetBadge());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"55555"), pAchievement2.GetBadge());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithImages429)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\22222.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");
        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\22222.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            switch (nImagesUploaded)
            {
                case 1:
                    return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                        "{\"Success\":true,\"Response\":{\"BadgeIter\":\"76543\"}}");

                case 2:
                    return ra::services::Http::Response(ra::services::Http::StatusCode::TooManyRequests, "");

                case 3:
                    return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                        "{\"Success\":true,\"Response\":{\"BadgeIter\":\"55555\"}}");

                default:
                    return ra::services::Http::Response(ra::services::Http::StatusCode::NotImplemented, "");
            }
        });

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=55555&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(3, nImagesUploaded);
        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement1.GetBadge());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"55555"), pAchievement2.GetBadge());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithSameImage)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\12345.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount()); // single task for image upload - that will queue the two achievement tasks

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            const auto nBadgeId = nImagesUploaded == 1 ? 76543 : 55555;

            return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                ra::util::String::Printf("{\"Success\":true,\"Response\":{\"BadgeIter\":\"%d\"}}", nBadgeId));
        });

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":\"true\",\"AchievementID\":2}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(1, nImagesUploaded);
        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement1.GetBadge());
        Assert::AreEqual(AssetChanges::None, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement2.GetBadge());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithFailedImages)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\22222.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");
        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\22222.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            return ra::services::Http::Response(ra::itoe<ra::services::Http::StatusCode>(422),
                "{\"Success\":false,\"Status\":422,\"Code\":\"invalid_parameter\",\"Error\":\"Invalid file type\"}");
        });

        // No need to mock achievement APIs. Image fail will prevent them.

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(2, nImagesUploaded);
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"local\\12345.png"), pAchievement1.GetBadge());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"local\\22222.png"), pAchievement2.GetBadge());

        vmUpload.AssertFailed(0, 2, L"* Title1: Invalid file type\n* Title2: Invalid file type");
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithSameFailedImage)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\12345.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            return ra::services::Http::Response(ra::itoe<ra::services::Http::StatusCode>(422),
                "{\"Success\":false,\"Status\":422,\"Code\":\"invalid_parameter\",\"Error\":\"Invalid file type\"}");
        });

        // No need to mock achievement APIs. Image fail will prevent them.

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(1, nImagesUploaded);
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"local\\12345.png"), pAchievement1.GetBadge());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"local\\12345.png"), pAchievement2.GetBadge());

        vmUpload.AssertFailed(0, 2, L"* Title1: Invalid file type\n* Title2: Invalid file type");
    }

    TEST_METHOD(TestMultiplePromotedAchievementsWithImagesOneFailed)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pAchievement1 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title1", L"Desc1", L"local\\12345.png", "0xH1234=1");
        auto& pAchievement2 = vmUpload.AddAchievement(AssetCategory::Promoted, 5, L"Title2", L"Desc2", L"local\\22222.png", "0xH1234=1");
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement1.GetChanges());
        Assert::AreEqual(AssetChanges::Unpublished, pAchievement2.GetChanges());

        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\12345.png", "PNG");
        vmUpload.mockFileSystem.MockFile(L"RACache\\Badges\\local\\22222.png", "PNG");

        vmUpload.QueueAsset(pAchievement1);
        vmUpload.QueueAsset(pAchievement2);
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        int nImagesUploaded = 0;
        vmUpload.mockHttpRequester.SetResponseHandler([&nImagesUploaded](const ra::services::Http::Request&)
        {
            ++nImagesUploaded;

            const auto nBadgeId = nImagesUploaded == 1 ? 76543 : 55555;

            return ra::services::Http::Response(ra::services::Http::StatusCode::OK,
                ra::util::String::Printf("{\"Success\":true,\"Response\":{\"BadgeIter\":\"%d\"}}", nBadgeId));
        });

        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=1&g=22&n=Title1&d=Desc1&m=0xH1234%3d1&z=5&f=3&b=76543&x=&h=4a775f085d6283c92d427e6c4b1545eb",
            "{\"Success\":\"true\",\"AchievementID\":1}"
        );
        vmUpload.mockRcClient.MockResponse(
            "r=uploadachievement&u=User&t=APITOKEN&a=2&g=22&n=Title2&d=Desc2&m=0xH1234%3d1&z=5&f=3&b=55555&x=&h=110ae1cb34baa79719a0836a4b8adbc5",
            "{\"Success\":false,\"Status\":404,\"Code\":\"not_found\",\"Error\":\"Not Found\"}", 404
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(2, nImagesUploaded);
        Assert::AreEqual(AssetChanges::None, pAchievement1.GetChanges());
        Assert::AreEqual(std::wstring(L"76543"), pAchievement1.GetBadge());

        // badge was successfully uploaded, but achievement failed so it should remain modified
        // the AssetListViewModel will follow up with a save local, which will change the state to Unpublished
        Assert::AreEqual(AssetChanges::Modified, pAchievement2.GetChanges());
        Assert::AreEqual(std::wstring(L"55555"), pAchievement2.GetBadge());

        vmUpload.AssertFailed(1, 1, L"* Title2: Not Found");
    }

    TEST_METHOD(TestSingleLocalLeaderboard)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pLeaderboard = vmUpload.AddLeaderboard(AssetCategory::Local, L"Title1", L"Desc1", "0xH1234=1", "0xH1234=2", "0xH1234=3", "0xH2345", ra::data::Value::Format::Score);
        Assert::AreEqual(AssetChanges::Unpublished, pLeaderboard.GetChanges());

        vmUpload.QueueAsset(pLeaderboard);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadleaderboard&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
            "{\"Success\":\"true\",\"LeaderboardID\":7716}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // newly published local leaderboard should be changed to unpromoted and have it's ID updated
        Assert::AreEqual(AssetCategory::Unpromoted, pLeaderboard.GetCategory());
        Assert::AreEqual(7716U, pLeaderboard.GetID());
        Assert::AreEqual(AssetChanges::None, pLeaderboard.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleLocalLeaderboardSubset)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockGameContext.Assets().AddAchievementSet(22, 33, L"Subset", ra::data::models::AchievementSetType::Bonus);
        auto& pLeaderboard = vmUpload.AddLeaderboard(AssetCategory::Local, L"Title1", L"Desc1", "0xH1234=1",
                                                     "0xH1234=2", "0xH1234=3", "0xH2345", ra::data::Value::Format::Score);
        pLeaderboard.SetSubsetID(22U);
        Assert::AreEqual(AssetChanges::Unpublished, pLeaderboard.GetChanges());

        vmUpload.QueueAsset(pLeaderboard);
        Assert::AreEqual({1U}, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadleaderboard&u=User&t=APITOKEN&g=33&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
            "{\"Success\":\"true\",\"LeaderboardID\":7716}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // newly published local leaderboard should be changed to unpromoted and have it's ID updated
        Assert::AreEqual(AssetCategory::Unpromoted, pLeaderboard.GetCategory());
        Assert::AreEqual(7716U, pLeaderboard.GetID());
        Assert::AreEqual(AssetChanges::None, pLeaderboard.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleLocalLeaderboardNoClaim)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pLeaderboard = vmUpload.AddLeaderboard(AssetCategory::Local, L"Title1", L"Desc1", "0xH1234=1", "0xH1234=2", "0xH1234=3", "0xH2345", ra::data::Value::Format::Score);
        Assert::AreEqual(AssetChanges::Unpublished, pLeaderboard.GetChanges());

        vmUpload.QueueAsset(pLeaderboard);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadleaderboard&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
            "{\"Success\":false,\"Status\":403,\"Code\":\"access_denied\",\"Error\":\"You must have an active claim on this game to perform this action.\"}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // newly published local leaderboard should be changed to unofficial and have it's ID updated
        Assert::AreEqual(AssetCategory::Local, pLeaderboard.GetCategory());
        Assert::AreEqual(AssetChanges::Unpublished, pLeaderboard.GetChanges());

        vmUpload.AssertFailed(0, 1, L"* Title1: You must have an active claim on this game to perform this action.");
    }

    TEST_METHOD(TestSingleLocalLeaderboard429)
    {
        AssetUploadViewModelHarness vmUpload;
        auto& pLeaderboard = vmUpload.AddLeaderboard(AssetCategory::Local, L"Title1", L"Desc1", "0xH1234=1", "0xH1234=2", "0xH1234=3", "0xH2345", ra::data::Value::Format::Score);
        Assert::AreEqual(AssetChanges::Unpublished, pLeaderboard.GetChanges());

        vmUpload.QueueAsset(pLeaderboard);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=uploadleaderboard&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
            "error code: 1015", 429
        );
        vmUpload.mockRcClient.OnBeforeResponse(
            "r=uploadleaderboard&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
            [&vmUpload]() {
                // 429 will trigger a Rest. Update the response so the next call succeeds.
                vmUpload.mockRcClient.MockResponse(
                    "r=uploadleaderboard&u=User&t=APITOKEN&g=22&n=Title1&d=Desc1&s=0xH1234%3d1&b=0xH1234%3d2&c=0xH1234%3d3&l=0xH2345&w=0&f=SCORE&m=unpromoted&h=b9e48151adc764317296ac777ab550f1",
                    "{\"Success\":\"true\",\"LeaderboardID\":7716}"
                );
            }
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        // newly published local leaderboard should be changed to unpromoted and have it's ID updated
        Assert::AreEqual(AssetCategory::Unpromoted, pLeaderboard.GetCategory());
        Assert::AreEqual(7716U, pLeaderboard.GetID());
        Assert::AreEqual(AssetChanges::None, pLeaderboard.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestRichPresence)
    {
        AssetUploadViewModelHarness vmUpload;
        ra::services::mocks::MockAchievementRuntime mockRuntime;
        ra::services::mocks::MockLocalStorage mockStorage;
        mockStorage.MockStoredData(ra::services::StorageItemType::RichPresence, std::to_wstring(vmUpload.GameId), "Display:\nThis is a test.");

        auto& pRichPresence = vmUpload.RichPresence();
        pRichPresence.ReloadRichPresenceScript();
        Assert::AreEqual(AssetChanges::Unpublished, pRichPresence.GetChanges());

        vmUpload.QueueAsset(pRichPresence);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitrichpresence&u=User&t=APITOKEN&g=22&d=Display%3a%0aThis+is+a+test.%0a",
            "{\"Success\":true}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, pRichPresence.GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteNew)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());
        Assert::IsFalse(vmUpload.mockDesktop.WasDialogShown());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteNewSubset)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockGameContext.Assets().AddAchievementSet(22, 33, L"Subset", ra::data::models::AchievementSetType::Bonus);
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({1U}, vmUpload.TaskCount());
        Assert::IsFalse(vmUpload.mockDesktop.WasDialogShown());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteDeleted)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetServerNote(0x1234, L"This is a note.");
        vmUpload.MemoryNotes().SetNote(0x1234, L"");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());
        Assert::IsFalse(vmUpload.mockDesktop.WasDialogShown());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteDifferentAuthor)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockUserContext.SetUsername("Author");
        vmUpload.MemoryNotes().SetServerNote(0x1234, L"Test");
        vmUpload.mockUserContext.SetUsername("Me");
        vmUpload.MemoryNotes().SetNote(0x1234, L"Test2");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        bool bWindowSeen = false;
        vmUpload.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Overwrite note for address 0x1234?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"Are you sure you want to replace Author's note:\n\nTest\n\nWith your note:\n\nTest2"), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::Yes;
        });

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::IsTrue(bWindowSeen);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=Me&t=APITOKEN&g=22&n=4660:Test2%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteDeletedDifferentAuthor)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockUserContext.SetUsername("Author");
        vmUpload.MemoryNotes().SetServerNote(0x1234, L"Test");
        vmUpload.mockUserContext.SetUsername("Me");
        vmUpload.MemoryNotes().SetNote(0x1234, L"");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        bool bWindowSeen = false;
        vmUpload.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Delete note for address 0x1234?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"Are you sure you want to delete Author's note:\n\nTest"), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::Yes;
        });

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::IsTrue(bWindowSeen);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=Me&t=APITOKEN&g=22&n=4660:%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestSingleMemoryNoteDifferentAuthorCancel)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockUserContext.SetUsername("Author");
        vmUpload.MemoryNotes().SetServerNote(0x1234, L"Test");
        vmUpload.mockUserContext.SetUsername("Me");
        vmUpload.MemoryNotes().SetNote(0x1234, L"Test2");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        bool bWindowSeen = false;
        vmUpload.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Overwrite note for address 0x1234?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"Are you sure you want to replace Author's note:\n\nTest\n\nWith your note:\n\nTest2"), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::No;
        });

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::IsTrue(bWindowSeen);
        Assert::AreEqual({ 0U }, vmUpload.TaskCount());

        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());
    }

    TEST_METHOD(TestSingleMemoryNoteDifferentLong)
    {
        std::wstring sLongNote;
        for (int i = 0; i < 48; ++i)
            sLongNote += L"Test" + std::to_wstring(i) + L" ";

        AssetUploadViewModelHarness vmUpload;
        vmUpload.mockUserContext.SetUsername("Author");
        vmUpload.MemoryNotes().SetServerNote(0x1234, sLongNote);
        vmUpload.mockUserContext.SetUsername("Me");
        vmUpload.MemoryNotes().SetNote(0x1234, L"Test");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        bool bWindowSeen = false;
        vmUpload.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Overwrite note for address 0x1234?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"Are you sure you want to replace Author's note:\n\n" \
                "Test0 Test1 Test2 Test3 Test4 Test5 Test6 Test7 Test8 Test9 Test10 Test11 Test12 Test13 " \
                "Test14 Test15 Test16 Test17 Test18 Test19 Test20 Test21 Test22 Test23 Test24 Test25 " \
                "Test26 Test27 Test28 Test29 Test30 Test31 Test32 Test33 Test34 Test35 Test36 Test..." \
                "\n\nWith your note:\n\nTest"), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::Yes;
        });

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::IsTrue(bWindowSeen);
        Assert::AreEqual({ 1U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=Me&t=APITOKEN&g=22&n=4660:Test%0a",
            "{\"Success\":true,\"SuccessfulAddresses\":[4660]}"
        );

        vmUpload.DoUpload();

        vmUpload.mockRcClient.AssertNoPendingRequests();
        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(1);
    }

    TEST_METHOD(TestMultipleMemoryNotes)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        vmUpload.MemoryNotes().SetNote(0x1235, L"This is another note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a4661:This+is+another+note.%0a",
            "{\"Success\":\"true\",\"SuccessfulAddresses\":[4660,4661]}"
        );
        vmUpload.DoUpload();
        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultipleMemoryNotesBatching)
    {
        AssetUploadViewModelHarness vmUpload;
        
        constexpr size_t NumNotes = 614;
        for (uint32_t nAddress = 0x1000; nAddress < 0x1000 + NumNotes * 2; nAddress += 2)
            vmUpload.MemoryNotes().SetNote(nAddress, ra::util::String::Printf(L"Note %u", nAddress));

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual(NumNotes, vmUpload.TaskCount());

        // setting visible starts the workers
        vmUpload.SetIsVisible(true);

        // this one task should run through all of the note requests
        vmUpload.mockThreadPool.ExecuteNextTask();

        Assert::AreEqual({ 100 }, vmUpload.GetProgress()); // 100%

        vmUpload.mockRcClient.AssertNumRequestsHandled(7); // 6 * 100 + 1 * 14
    }

    TEST_METHOD(TestMultipleMemoryNotesWithNewlines)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"[8-bit]\r\n0=True\r\n1=False");
        vmUpload.MemoryNotes().SetNote(0x1235, L"This is another note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        vmUpload.mockRcClient.MockResponse(
            "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:%5b8-bit%5d%5cr%5cn0%3dTrue%5cr%5cn1%3dFalse%0a4661:This+is+another+note.%0a",
            "{\"Success\":\"true\",\"SuccessfulAddresses\":[4660,4661]}"
        );

        vmUpload.DoUpload();
        vmUpload.mockRcClient.AssertNoPendingRequests();

        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultipleMemoryNotes429)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        vmUpload.MemoryNotes().SetNote(0x1235, L"This is another note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({2U}, vmUpload.TaskCount());

        // first response returns 429
        const std::string sApiParams = "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a4661:This+is+another+note.%0a";
        vmUpload.mockRcClient.MockResponse(sApiParams, "{\"Success\":\"true\"}", 429);

        // second response returns success
        int apiCount = 0;
        vmUpload.mockRcClient.OnBeforeResponse(sApiParams, [&apiCount, &vmUpload, &sApiParams]()
            {
                if (++apiCount == 2)
                    vmUpload.mockRcClient.MockResponse(sApiParams, "{\"Success\":\"true\",\"SuccessfulAddresses\":[4660,4661]}");
            });

        vmUpload.DoUpload();

        Assert::AreEqual(AssetChanges::None, vmUpload.MemoryNotes().GetChanges());

        vmUpload.AssertSuccess(2);
    }

    TEST_METHOD(TestMultipleMemoryNotesCompleteFailure)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        vmUpload.MemoryNotes().SetNote(0x1235, L"This is another note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        const std::string sApiParams = "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a4661:This+is+another+note.%0a";
        vmUpload.mockRcClient.MockResponse(sApiParams, "{\"Success\":\"false\",\"Code\":\"invalid_parameter\",\"Error\":\"Improperly encoded notes list.\"}", 422);

        vmUpload.DoUpload();

        vmUpload.AssertFailed(0, 2, L"* Memory Note 0x1234: Improperly encoded notes list.\n* Memory Note 0x1235: Improperly encoded notes list.");
    }

    TEST_METHOD(TestMultipleMemoryNotesPartialFailure)
    {
        AssetUploadViewModelHarness vmUpload;
        vmUpload.MemoryNotes().SetNote(0x1234, L"This is a note.");
        vmUpload.MemoryNotes().SetNote(0x1235, L"This is another note.");
        Assert::AreEqual(AssetChanges::Unpublished, vmUpload.MemoryNotes().GetChanges());

        vmUpload.QueueAsset(vmUpload.MemoryNotes());
        Assert::AreEqual({ 2U }, vmUpload.TaskCount());

        const std::string sApiParams = "r=submitcodenotes&u=User&t=APITOKEN&g=22&n=4660:This+is+a+note.%0a4661:This+is+another+note.%0a";
        vmUpload.mockRcClient.MockResponse(sApiParams, "{\"Success\":\"false\",\"Code\":\"access_denied\",\"Error\":\"Access denied.\",\"SuccessfulAddresses\":[4661],\"AccessDeniedAddresses\":[4660]}", 403);

        vmUpload.DoUpload();

        vmUpload.AssertFailed(1, 1, L"* Memory Note 0x1234: Access denied.");
    }
};

} // namespace tests
} // namespace viewmodels
} // namespace ui
} // namespace ra
