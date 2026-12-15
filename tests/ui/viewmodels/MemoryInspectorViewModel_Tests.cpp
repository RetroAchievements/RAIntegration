#include "CppUnitTest.h"

#include "ui\viewmodels\MemoryInspectorViewModel.hh"

#include "tests\ui\UIAsserts.hh"
#include "tests\RA_UnitTestHelpers.h"

#include "tests\devkit\context\mocks\MockConsoleContext.hh"
#include "tests\devkit\context\mocks\MockEmulatorMemoryContext.hh"
#include "tests\devkit\context\mocks\MockRcClient.hh"
#include "tests\devkit\context\mocks\MockUserContext.hh"
#include "tests\devkit\services\mocks\MockConfiguration.hh"
#include "tests\devkit\services\mocks\MockLocalStorage.hh"
#include "tests\devkit\services\mocks\MockThreadPool.hh"
#include "tests\devkit\testutil\MemoryAsserts.hh"
#include "tests\mocks\MockAchievementRuntime.hh"
#include "tests\mocks\MockDesktop.hh"
#include "tests\mocks\MockGameContext.hh"
#include "tests\mocks\MockServer.hh"
#include "tests\mocks\MockWindowManager.hh"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace ra {
namespace ui {
namespace viewmodels {
namespace tests {

TEST_CLASS(MemoryInspectorViewModel_Tests)
{
private:
    class MemoryInspectorViewModelHarness : public MemoryInspectorViewModel
    {
    public:
        ra::api::mocks::MockServer mockServer;
        ra::context::mocks::MockRcClient mockRcClient;
        ra::context::mocks::MockConsoleContext mockConsoleContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorContext;
        ra::context::mocks::MockUserContext mockUserContext;
        ra::data::context::mocks::MockGameContext mockGameContext;
        ra::services::mocks::MockConfiguration mockConfiguration;
        ra::services::mocks::MockLocalStorage mockLocalStorage;
        ra::services::mocks::MockThreadPool mockThreadPool;
        ra::ui::mocks::MockDesktop mockDesktop;
        ra::ui::viewmodels::mocks::MockWindowManager mockWindowManager;

        void SetCurrentAddressText(const std::wstring& sValue) { SetValue(CurrentAddressTextProperty, sValue); }

        std::array<unsigned char, 32> memory{};

        GSL_SUPPRESS_F6 MemoryInspectorViewModelHarness()
        {
            InitializeNotifyTargets();

            for (size_t i = 0; i < memory.size(); ++i)
                memory.at(i) = gsl::narrow_cast<unsigned char>(i);

            mockEmulatorContext.MockMemory(memory);

            mockUserContext.SetUsername("Author");

            mockGameContext.SetGameId(22);
            mockGameContext.InitializeNotes();

            Viewer().DoFrame(); // load memory into viewer so CurrentAddress value can be read
        }

        ~MemoryInspectorViewModelHarness()
        {
            // ensure we stop monitoring the MemoryBookmarksViewModel before the MockWindowManager is destroyed
            Viewer().DetachNotifyTargets();
        }

        MemoryInspectorViewModelHarness(const MemoryInspectorViewModelHarness&) noexcept = delete;
        MemoryInspectorViewModelHarness& operator=(const MemoryInspectorViewModelHarness&) noexcept = delete;
        MemoryInspectorViewModelHarness(MemoryInspectorViewModelHarness&&) noexcept = delete;
        MemoryInspectorViewModelHarness& operator=(MemoryInspectorViewModelHarness&&) noexcept = delete;

        bool CurrentBitsVisible() const { return GetValue(CurrentBitsVisibleProperty); }

        const std::wstring FindNote(ra::data::ByteAddress nAddress) const
        {
            const auto* pMemoryNotes = mockGameContext.Assets().FindMemoryNotes();
            const auto* pNote = pMemoryNotes ? pMemoryNotes->FindNote(nAddress) : nullptr;
            return pNote ? pNote->GetNote() : L"";
        }

        void PreparePublish(ra::data::ByteAddress nAddress, std::wstring sNote)
        {
            std::string sApiParams = ra::util::String::Printf("r=submitcodenotes&u=Author&t=APITOKEN&g=22&n=%d:%s%s", nAddress, sNote, "%0a");
            mockRcClient.MockResponse(sApiParams, ra::util::String::Printf("{\"Success\":true,\"SuccessfulAddresses\":[%d]}", nAddress));
            mockRcClient.OnBeforeResponse(sApiParams, [this, nAddress]() { m_nPublishedAddress = nAddress; });

            mockThreadPool.SetSynchronous(true);

            SetValue(CanModifyNotesProperty, true);

            mockGameContext.Assets().FindMemoryNotes()->SetNote(nAddress, sNote);
            SetCurrentAddress(nAddress);

            Assert::AreEqual(sNote, GetCurrentAddressNote());
        }

        void PreparePublishFailure(ra::data::ByteAddress nAddress, std::wstring sNote)
        {
            std::string sApiParams = ra::util::String::Printf("r=submitcodenotes&u=Author&t=APITOKEN&g=22&n=%d:%s%s", nAddress, sNote, "%0a");
            mockRcClient.MockResponse(sApiParams, ra::util::String::Printf("{\"Success\":false,\"Code\":\"access_denied\",\"Error\":\"Access denied.\",\"SuccessfulAddresses\":[],\"AccessDeniedAddresses\":[%d]}", nAddress), 403);
            mockRcClient.OnBeforeResponse(sApiParams, [this, nAddress]() { m_nPublishedAddress = nAddress; });

            mockThreadPool.SetSynchronous(true);

            SetValue(CanModifyNotesProperty, true);

            mockGameContext.Assets().FindMemoryNotes()->SetNote(nAddress, sNote);
            SetCurrentAddress(nAddress);

            Assert::AreEqual(sNote, GetCurrentAddressNote());
        }

        ra::data::ByteAddress GetPublishedAddress() const noexcept { return m_nPublishedAddress; }

    private:
        ra::data::ByteAddress m_nPublishedAddress = 0U;
    };


public:
    TEST_METHOD(TestInitialValues)
    {
        MemoryInspectorViewModelHarness inspector;

        Assert::AreEqual({ 0U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0000"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 0 0"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.CanModifyNotes());

        Assert::AreEqual({ 0U }, inspector.Viewer().GetAddress());
    }

    TEST_METHOD(TestSetCurrentAddress)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.SetCurrentAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        Assert::AreEqual({ 3U }, inspector.Viewer().GetAddress());
    }

    TEST_METHOD(TestSetCurrentAddressText)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.SetCurrentAddressText(L"3");

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"3"), inspector.GetCurrentAddressText()); /* don't update text when user types in partial address */
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        Assert::AreEqual({ 3U }, inspector.Viewer().GetAddress());
    }

    TEST_METHOD(TestSetCurrentAddressWithNote)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.SetCurrentAddress({ 3U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote({3U}, L"Note on 3");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({3U}, L"Note on 3");

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"Note on 3"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        // update note directly as SetCurrentNoteAddress doesn't cause UpdateNoteButtons to be called
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({3U}, L"Modified Note on 3");

        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestSetCurrentAddressWithNoteIndirect)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote({3U}, L"[8-bit Pointer]\n+1 Test");

        inspector.SetCurrentAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[8-bit Pointer]\n+1 Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        inspector.SetCurrentAddress({ 4U });

        Assert::AreEqual({ 4U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0004"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[Indirect from 0x0003]\r\nTest"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 1 0 0"), inspector.GetCurrentAddressBits());
        Assert::IsTrue(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        inspector.mockEmulatorContext.WriteMemoryByte({3U}, 2);
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();
        
        Assert::AreEqual({ 4U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0004"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 1 0 0"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        // $3 = 2 + 1 = 3, so 3 is currently indirectly pointing it itself
        // expect to find the original note, not the indirect one
        inspector.SetCurrentAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[8-bit Pointer]\n+1 Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 0"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestSetCurrentAddressWithNoteStruct)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote({ 3U }, L"[10-byte struct]\n+1 Test");

        inspector.SetCurrentAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[10-byte struct]\n+1 Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        inspector.SetCurrentAddress({ 4U });

        Assert::AreEqual({ 4U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0004"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[Struct at 0x0003]\r\nTest"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 1 0 0"), inspector.GetCurrentAddressBits());
        Assert::IsTrue(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestSetCurrentAddressWithNoteArray)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote({ 3U }, L"[2x6 bytes]\n+1 Test");

        inspector.SetCurrentAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[2x6 bytes]\n+1 Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::IsFalse(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        inspector.SetCurrentAddress({ 4U });

        Assert::AreEqual({ 4U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0004"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[Array at 0x0003, element 0]\r\nTest"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 1 0 0"), inspector.GetCurrentAddressBits());
        Assert::IsTrue(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());

        inspector.SetCurrentAddress({ 10U });

        Assert::AreEqual({ 10U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x000a"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"[Array at 0x0003, element 1]\r\nTest"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 1 0 1 0"), inspector.GetCurrentAddressBits());
        Assert::IsTrue(inspector.IsCurrentAddressNoteReadOnly());
        Assert::IsTrue(inspector.CanEditCurrentAddressNote());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestSetCurrentAddressKeepsSelectedSearchResult)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.Search().BeginNewSearch();
        inspector.Search().ApplyFilter();
        Assert::AreEqual({ 9U }, inspector.Search().Results().Count());
        inspector.Search().Results().GetItemAt(3)->SetSelected(true);

        inspector.SetCurrentAddress({ 3U });

        Assert::IsTrue(inspector.Search().Results().GetItemAt(3)->IsSelected());
        Assert::IsTrue(inspector.Search().HasSelection());
    }

    TEST_METHOD(TestSetCurrentAddressClearsSelectedSearchResultForAlternateAddress)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.Search().BeginNewSearch();
        inspector.Search().ApplyFilter();
        Assert::AreEqual({ 9U }, inspector.Search().Results().Count());
        inspector.Search().Results().GetItemAt(3)->SetSelected(true);

        inspector.SetCurrentAddress({ 4U });

        // Item 3 is no longer selected
        Assert::IsFalse(inspector.Search().Results().GetItemAt(3)->IsSelected());

        // Item 4 does not get selected
        Assert::IsFalse(inspector.Search().Results().GetItemAt(4)->IsSelected());

        Assert::IsFalse(inspector.Search().HasSelection());
    }

    TEST_METHOD(TestSetViewerAddress)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.Viewer().SetAddress({ 3U });

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());

        Assert::AreEqual({ 3U }, inspector.Viewer().GetAddress());
    }

    TEST_METHOD(TestToggleBit)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.Viewer().SetAddress({ 3U });

        Assert::AreEqual({ 0x03 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());

        inspector.ToggleBit(6);
        Assert::AreEqual({ 0x43 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 1 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());

        inspector.ToggleBit(1);
        Assert::AreEqual({ 0x41 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 1 0 0 0 0 0 1"), inspector.GetCurrentAddressBits());
    }

    TEST_METHOD(TestToggleBitWhileFrozen)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.Viewer().SetAddress({ 3U });

        inspector.mockWindowManager.MemoryBookmarks.InitializeNotifyTargets();
        inspector.mockWindowManager.MemoryBookmarks.AddBookmark(3, ra::data::Memory::Size::EightBit);
        auto* pNote = inspector.mockWindowManager.MemoryBookmarks.Bookmarks().Items().GetItemAt<MemoryBookmarksViewModel::MemoryBookmarkViewModel>(0);
        Expects(pNote != nullptr);
        Assert::AreEqual(std::wstring(L"03"), pNote->GetCurrentValue());
        Assert::AreEqual((int)MemoryBookmarksViewModel::BookmarkBehavior::None, (int)pNote->GetBehavior());

        Assert::AreEqual({ 0x03 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());

        inspector.ToggleBit(6);
        Assert::AreEqual({ 0x43 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 1 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());
        Assert::AreEqual(std::wstring(L"43"), pNote->GetCurrentValue());

        pNote->SetBehavior(MemoryBookmarksViewModel::BookmarkBehavior::Frozen);
        Assert::AreEqual((int)MemoryBookmarksViewModel::BookmarkBehavior::Frozen, (int)pNote->GetBehavior());

        inspector.ToggleBit(1);
        Assert::AreEqual({ 0x41 }, inspector.memory.at(3));
        Assert::AreEqual(std::wstring(L"0 1 0 0 0 0 0 1"), inspector.GetCurrentAddressBits());
        Assert::AreEqual(std::wstring(L"41"), pNote->GetCurrentValue());
    }

    TEST_METHOD(TestCurrentBitsVisible)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.Viewer().SetAddress({ 3U });
        Assert::AreEqual(ra::data::Memory::Size::EightBit, inspector.Viewer().GetSize());
        Assert::IsTrue(inspector.CurrentBitsVisible());

        inspector.Viewer().SetSize(ra::data::Memory::Size::SixteenBit);
        Assert::IsFalse(inspector.CurrentBitsVisible());

        inspector.Viewer().SetSize(ra::data::Memory::Size::ThirtyTwoBit);
        Assert::IsFalse(inspector.CurrentBitsVisible());

        inspector.Viewer().SetSize(ra::data::Memory::Size::ThirtyTwoBitBigEndian);
        Assert::IsFalse(inspector.CurrentBitsVisible());

        inspector.Viewer().SetSize(ra::data::Memory::Size::EightBit);
        Assert::IsTrue(inspector.CurrentBitsVisible());
    }

    TEST_METHOD(TestOpenNotesList)
    {
        MemoryInspectorViewModelHarness inspector;

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MemoryNotesViewModel>([&bWindowSeen](ra::ui::viewmodels::MemoryNotesViewModel&)
        {
            bWindowSeen = true;
            return ra::ui::DialogResult::OK;
        });

        inspector.OpenNotesList();
        Assert::IsTrue(bWindowSeen);
    }

    TEST_METHOD(TestNextNote)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId({ 3 });
        inspector.mockGameContext.SetNote({ 8 }, L"Eight");
        inspector.mockGameContext.SetNote({ 12 }, L"Twelve");
        inspector.mockGameContext.SetNote({ 16 }, L"Sixteen");
        inspector.mockGameContext.SetNote({ 20 }, L"Twenty");

        inspector.SetCurrentAddress(14);
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());

        Assert::IsTrue(inspector.NextNote());
        Assert::AreEqual({ 16 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Sixteen"), inspector.GetCurrentAddressNote());

        Assert::IsTrue(inspector.NextNote());
        Assert::AreEqual({ 20 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Twenty"), inspector.GetCurrentAddressNote());

        Assert::IsFalse(inspector.NextNote());
        Assert::AreEqual({ 20 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Twenty"), inspector.GetCurrentAddressNote());
    }

    TEST_METHOD(TestPreviousNote)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId({ 3 });
        inspector.mockGameContext.SetNote({ 8 }, L"Eight");
        inspector.mockGameContext.SetNote({ 12 }, L"Twelve");
        inspector.mockGameContext.SetNote({ 16 }, L"Sixteen");
        inspector.mockGameContext.SetNote({ 20 }, L"Twenty");

        inspector.SetCurrentAddress(14);
        Assert::AreEqual(std::wstring(), inspector.GetCurrentAddressNote());

        Assert::IsTrue(inspector.PreviousNote());
        Assert::AreEqual({ 12 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Twelve"), inspector.GetCurrentAddressNote());

        Assert::IsTrue(inspector.PreviousNote());
        Assert::AreEqual({ 8 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Eight"), inspector.GetCurrentAddressNote());

        Assert::IsFalse(inspector.PreviousNote());
        Assert::AreEqual({ 8 }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"Eight"), inspector.GetCurrentAddressNote());
    }

    TEST_METHOD(TestPublishCurrentAddressNoteNew)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.PreparePublish(0x12, L"Test");

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel&)
        {
            bWindowSeen = true;
            return ra::ui::DialogResult::No;
        });

        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        inspector.PublishCurrentAddressNote();

        Assert::IsFalse(bWindowSeen);
        Assert::AreEqual(0x12U, inspector.GetPublishedAddress());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestPublishCurrentAddressNoteDelete)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote(0x12, L"Test");
        inspector.PreparePublish(0x12, L"");

        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        inspector.PublishCurrentAddressNote();

        Assert::AreEqual(0x12U, inspector.GetPublishedAddress());
        Assert::IsFalse(inspector.CanPublishCurrentAddressNote());
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestPublishCurrentAddressNoteCancel)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote(0x12, L"Test");
        inspector.mockUserContext.SetUsername("Me");
        inspector.PreparePublish(0x12, L"Test2");

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Overwrite note for address 0x0012?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"Are you sure you want to replace Author's note:\n\nTest\n\nWith your note:\n\nTest2"), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::No;
        });

        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        inspector.PublishCurrentAddressNote();

        Assert::AreEqual(0U, inspector.GetPublishedAddress());
        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
        Assert::IsTrue(bWindowSeen);
    }
    
    TEST_METHOD(TestRevertCurrentAddressNoteApprove)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote(0x12, L"Test");
        inspector.mockUserContext.SetUsername("Me");
        inspector.PreparePublish(0x12, L"Test2");

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Revert note for address 0x0012?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"This will discard all local work and revert the note to the last state retrieved from the server."), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::Yes;
        });

        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
        inspector.RevertCurrentAddressNote();

        Assert::IsTrue(bWindowSeen);
        Assert::IsFalse(inspector.CanRevertCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"Test"), inspector.FindNote(0x12));
        Assert::IsFalse(inspector.mockGameContext.Assets().FindMemoryNotes()->IsNoteModified(0x12));
    }

    TEST_METHOD(TestRevertCurrentAddressNoteCancel)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetServerNote(0x12, L"Test");
        inspector.mockUserContext.SetUsername("Me");
        inspector.PreparePublish(0x12, L"Test2");

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox)
        {
            Assert::AreEqual(std::wstring(L"Revert note for address 0x0012?"), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"This will discard all local work and revert the note to the last state retrieved from the server."), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::No;
        });

        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
        inspector.RevertCurrentAddressNote();

        Assert::IsTrue(bWindowSeen);
        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"Test2"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"Test2"), inspector.FindNote(0x12));
        Assert::IsTrue(inspector.mockGameContext.Assets().FindMemoryNotes()->IsNoteModified(0x12));
    }

    TEST_METHOD(TestPublishCurrentAddressNoteFailed)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.PreparePublishFailure(0x12, L"Test");

        bool bWindowSeen = false;
        inspector.mockDesktop.ExpectWindow<ra::ui::viewmodels::MessageBoxViewModel>([&bWindowSeen](ra::ui::viewmodels::MessageBoxViewModel& vmMessageBox) {
            Assert::AreEqual(std::wstring(L"Publish failed."), vmMessageBox.GetHeader());
            Assert::AreEqual(std::wstring(L"0 items successfully uploaded.\n\n1 items failed:\n* Memory Note 0x0012: Access denied."), vmMessageBox.GetMessage());
            Assert::AreEqual(ra::ui::viewmodels::MessageBoxViewModel::Buttons::OK, vmMessageBox.GetButtons());

            bWindowSeen = true;
            return ra::ui::DialogResult::OK;
        });

        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        inspector.PublishCurrentAddressNote();

        Assert::IsTrue(bWindowSeen);
        Assert::IsTrue(inspector.CanPublishCurrentAddressNote());
        Assert::IsTrue(inspector.CanRevertCurrentAddressNote());
    }

    TEST_METHOD(TestActiveGameChanged)
    {
        MemoryInspectorViewModelHarness inspector;
        Assert::AreEqual(std::wstring(L"Memory Inspector [no game loaded]"), inspector.GetWindowTitle());
        Assert::IsFalse(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({ 3 });
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector"), inspector.GetWindowTitle());
        Assert::IsTrue(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({ 0 });
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector [no game loaded]"), inspector.GetWindowTitle());
        Assert::IsFalse(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({ 5 });
        inspector.mockGameContext.SetMode(ra::data::context::GameContext::Mode::CompatibilityTest);
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector [compatibility mode]"), inspector.GetWindowTitle());
        Assert::IsTrue(inspector.CanModifyNotes());
    }

    TEST_METHOD(TestActiveGameChangedOffline)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockConfiguration.SetFeatureEnabled(ra::services::Feature::Offline, true);
        Assert::AreEqual(std::wstring(L"Memory Inspector [no game loaded]"), inspector.GetWindowTitle());
        Assert::IsFalse(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({3});
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector"), inspector.GetWindowTitle());
        Assert::IsTrue(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({0});
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector [no game loaded]"), inspector.GetWindowTitle());
        Assert::IsFalse(inspector.CanModifyNotes());

        inspector.mockGameContext.SetGameId({5});
        inspector.mockGameContext.SetMode(ra::data::context::GameContext::Mode::CompatibilityTest);
        inspector.mockGameContext.NotifyActiveGameChanged();
        Assert::AreEqual(std::wstring(L"Memory Inspector [compatibility mode]"), inspector.GetWindowTitle());
        Assert::IsTrue(inspector.CanModifyNotes());
    }

    TEST_METHOD(TestActiveGameChangedClearsSearchResults)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId({ 3 });

        std::array<uint8_t, 32> memory{};
        for (size_t i = 0; i < memory.size(); ++i)
            memory.at(i) = gsl::narrow_cast<unsigned char>(i);

        inspector.mockEmulatorContext.MockMemory(memory);
        inspector.Search().BeginNewSearch();

        inspector.Search().SetComparisonType(ComparisonType::GreaterThan);
        inspector.Search().SetValueType(ra::services::SearchFilterType::InitialValue);

        memory.at(10) = 20;
        memory.at(20) = 30;
        inspector.Search().ApplyFilter();
        Assert::AreEqual({ 2U }, inspector.Search().GetResultCount());
        Assert::AreEqual({ 2U }, inspector.Search().Results().Count());

        inspector.mockGameContext.SetGameId({ 4 });
        inspector.mockGameContext.NotifyActiveGameChanged();

        Assert::AreEqual({ 0U }, inspector.Search().GetResultCount());
        Assert::AreEqual({ 0U }, inspector.Search().Results().Count());
    }

    TEST_METHOD(TestCompatibilityModeChangedDoesNotClearSearchResults)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId({ 3 });
        inspector.mockGameContext.NotifyActiveGameChanged();

        std::array<uint8_t, 32> memory{};
        for (size_t i = 0; i < memory.size(); ++i)
            memory.at(i) = gsl::narrow_cast<unsigned char>(i);

        inspector.mockEmulatorContext.MockMemory(memory);
        inspector.Search().BeginNewSearch();

        inspector.Search().SetComparisonType(ComparisonType::GreaterThan);
        inspector.Search().SetValueType(ra::services::SearchFilterType::InitialValue);

        memory.at(10) = 20;
        memory.at(20) = 30;
        inspector.Search().ApplyFilter();
        Assert::AreEqual({ 2U }, inspector.Search().GetResultCount());
        Assert::AreEqual({ 2U }, inspector.Search().Results().Count());

        inspector.mockGameContext.SetMode(ra::data::context::GameContext::Mode::CompatibilityTest);
        inspector.mockGameContext.NotifyActiveGameChanged();

        Assert::AreEqual({ 2U }, inspector.Search().GetResultCount());
        Assert::AreEqual({ 2U }, inspector.Search().Results().Count());
    }

    TEST_METHOD(TestEndGameLoad)
    {
        MemoryInspectorViewModelHarness inspector;
        inspector.mockGameContext.SetGameId({ 3 });
        inspector.mockGameContext.SetNote({ 3U }, L"Test");
        inspector.mockGameContext.SetNote({ 5U }, L"Test2");

        inspector.mockGameContext.NotifyGameLoad();

        Assert::AreEqual({ 3U }, inspector.GetCurrentAddress());
        Assert::AreEqual(std::wstring(L"0x0003"), inspector.GetCurrentAddressText());
        Assert::AreEqual(std::wstring(L"Test"), inspector.GetCurrentAddressNote());
        Assert::AreEqual(std::wstring(L"0 0 0 0 0 0 1 1"), inspector.GetCurrentAddressBits());

        Assert::AreEqual({ 3U }, inspector.Viewer().GetAddress());
    }

    TEST_METHOD(TestBookmarkCurrentAddress)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.SetCurrentAddress(2U);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 2U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());

        inspector.Viewer().SetSize(ra::data::Memory::Size::ThirtyTwoBit);
        inspector.SetCurrentAddress(5U);
        inspector.BookmarkCurrentAddress();

        Assert::AreEqual({ 2U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 2U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
        Assert::AreEqual({ 5U }, pBookmarks.Items().GetItemAt(1)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::ThirtyTwoBit, pBookmarks.Items().GetItemAt(1)->GetSize());

        inspector.Viewer().SetSize(ra::data::Memory::Size::ThirtyTwoBitBigEndian);
        inspector.SetCurrentAddress(12U);
        inspector.BookmarkCurrentAddress();

        Assert::AreEqual({ 3U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 2U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
        Assert::AreEqual({ 5U }, pBookmarks.Items().GetItemAt(1)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::ThirtyTwoBit, pBookmarks.Items().GetItemAt(1)->GetSize());
        Assert::AreEqual({ 12U }, pBookmarks.Items().GetItemAt(2)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::ThirtyTwoBitBigEndian, pBookmarks.Items().GetItemAt(2)->GetSize());
    }

    TEST_METHOD(TestBookmarkCurrentAddressIndirect)
    {
        MemoryInspectorViewModelHarness inspector;
        ra::services::mocks::MockAchievementRuntime mockAchievementRuntime;

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\n"
            L"+4: [32-bit] Current HP\n"
            L"+8: [32-bit] Max HP");
        inspector.mockGameContext.DoFrame(); // force indirect memory note initialization

        inspector.SetCurrentAddress(16U);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({1U}, pBookmarks.Items().Count());
        Assert::AreEqual({16U}, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::ThirtyTwoBit, pBookmarks.Items().GetItemAt(0)->GetSize());
        Assert::AreEqual(std::string("I:0xX0004_M:0xX0004"), pBookmarks.Items().GetItemAt(0)->GetIndirectAddress());
        Assert::AreEqual(std::wstring(L"[32-bit] Current HP"), pBookmarks.Items().GetItemAt(0)->GetRealNote());
    }

    TEST_METHOD(TestBookmarkCurrentAddressArray)
    {
        MemoryInspectorViewModelHarness inspector;
        ra::services::mocks::MockAchievementRuntime mockAchievementRuntime;

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Party data\n"
            L"+4: [4x16-bytes] Character data\n"
            L"+|8: [32-bit] Max HP");
        inspector.mockGameContext.DoFrame(); // force indirect memory note initialization

        inspector.SetCurrentAddress(24U); // 12 + 4 + 8
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 24U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::ThirtyTwoBit, pBookmarks.Items().GetItemAt(0)->GetSize());
        Assert::AreEqual(std::string("I:0xX0004_M:0xX000c"), pBookmarks.Items().GetItemAt(0)->GetIndirectAddress());
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), pBookmarks.Items().GetItemAt(0)->GetRealNote());
    }

    TEST_METHOD(TestBookmarkCurrentAddressInsideValueNote)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U }, L"[16-bit] Score");

        inspector.SetCurrentAddress(5U);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 4U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::SixteenBit, pBookmarks.Items().GetItemAt(0)->GetSize());
    }

    TEST_METHOD(TestBookmarkCurrentAddressInsideMultiByteNote)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U }, L"[16 bytes] Player Struct");

        inspector.SetCurrentAddress(5U);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 5U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
    }

    TEST_METHOD(TestBookmarkCurrentAddressArrayElementNoField)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[4x1 bytes] Items");

        inspector.SetCurrentAddress(6U);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 6U }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
    }

    TEST_METHOD(TestBookmarkCurrentAddressNestedArray)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 0x10U },
            L"[32 bytes] Outer\n"
            L"+4=[4x4 bytes] Inner");

        inspector.SetCurrentAddress(0x1dU);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 0x1dU }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
    }

    TEST_METHOD(TestBookmarkCurrentAddressDeeplyNestedArray)
    {
        MemoryInspectorViewModelHarness inspector;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 0x10U },
            L"[64 bytes] Outer\n"
            L"+4=[4x8 bytes] Mid\n"
            L"+|0=[2x2 bytes] Inner");

        inspector.SetCurrentAddress(0x1fU);
        inspector.BookmarkCurrentAddress();

        const auto& pBookmarks = inspector.mockWindowManager.MemoryBookmarks.Bookmarks();
        Assert::AreEqual({ 1U }, pBookmarks.Items().Count());
        Assert::AreEqual({ 0x1fU }, pBookmarks.Items().GetItemAt(0)->GetAddress());
        Assert::AreEqual(ra::data::Memory::Size::EightBit, pBookmarks.Items().GetItemAt(0)->GetSize());
    }
};

} // namespace tests
} // namespace viewmodels
} // namespace ui
} // namespace ra
