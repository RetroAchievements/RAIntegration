#include "CppUnitTest.h"

#include "ui\viewmodels\StructuredDataBrowserViewModel.hh"

#include "tests\devkit\context\mocks\MockConsoleContext.hh"
#include "tests\devkit\context\mocks\MockDevKitContext.hh"
#include "tests\devkit\context\mocks\MockEmulatorMemoryContext.hh"
#include "tests\devkit\context\mocks\MockUserContext.hh"
#include "tests\devkit\services\mocks\MockLocalStorage.hh"
#include "tests\devkit\services\mocks\MockLogger.hh"
#include "tests\devkit\testutil\MemoryAsserts.hh" // VCIC-Excluded: Provides ToString<Memory::Format,Memory::Size> for Assert
#include "tests\mocks\MockClipboard.hh"
#include "tests\mocks\MockGameContext.hh"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace ra {
namespace ui {
namespace viewmodels {
namespace tests {

TEST_CLASS(StructuredDataBrowserViewModel_Tests)
{
private:
    class StructuredDataBrowserViewModelHarness : public StructuredDataBrowserViewModel
    {
    public:
        ra::context::mocks::MockConsoleContext mockConsoleContext;
        ra::context::mocks::MockDevKitContext mockDevKitContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorContext;
        ra::context::mocks::MockUserContext mockUserContext;
        ra::data::context::mocks::MockGameContext mockGameContext;
        ra::services::mocks::MockClipboard mockClipboard;
        ra::services::mocks::MockLocalStorage mockLocalStorage;
        ra::services::mocks::MockLogger mockLogger;

        std::array<unsigned char, 32> memory{};

        GSL_SUPPRESS_F6 StructuredDataBrowserViewModelHarness()
        {
            InitializeNotifyTargets();

            for (size_t i = 0; i < memory.size(); ++i)
                memory.at(i) = gsl::narrow_cast<unsigned char>(i);

            mockEmulatorContext.MockMemory(memory);

            mockUserContext.SetUsername("Author");

            mockGameContext.InitializeNotes();

            SetIsVisible(true);
        }

        ~StructuredDataBrowserViewModelHarness() = default;

        StructuredDataBrowserViewModelHarness(const StructuredDataBrowserViewModelHarness&) noexcept = delete;
        StructuredDataBrowserViewModelHarness& operator=(const StructuredDataBrowserViewModelHarness&) noexcept = delete;
        StructuredDataBrowserViewModelHarness(StructuredDataBrowserViewModelHarness&&) noexcept = delete;
        StructuredDataBrowserViewModelHarness& operator=(StructuredDataBrowserViewModelHarness&&) noexcept = delete;

        GSL_SUPPRESS_C128
        void DoFrame()
        {
            mockGameContext.DoFrame(); // ensure note pointers get updated
            StructuredDataBrowserViewModel::DoFrame();
        }

        void AssertField(gsl::index nIndex, int32_t nOffset, ra::data::ByteAddress nAddress,
            const std::wstring& sOffset, const std::wstring& sDescription,
            ra::data::Memory::Size nSize, ra::data::Memory::Format nFormat, const std::wstring& sCurrentValue)
        {
            const auto* pField = Fields().Items().GetItemAt<StructFieldViewModel>(nIndex);
            Assert::IsNotNull(pField);
            Ensures(pField != nullptr);
            Assert::AreEqual(nOffset, pField->m_nOffset, L"nOffset");
            Assert::AreEqual(nAddress, pField->GetAddress(), L"nAddress");
            Assert::AreEqual(sOffset, pField->GetOffset(), L"sOffset");
            Assert::AreEqual(sDescription, pField->GetDescription(), L"sDescription");
            Assert::AreEqual(nSize, pField->GetSize(), L"nSize");
            Assert::AreEqual(nFormat, pField->GetFormat(), L"nFormat");
            Assert::AreEqual(sCurrentValue, pField->GetCurrentValue(), L"sCurrentValue");
        }

        void AssertFieldFullNote(gsl::index nIndex, const std::wstring& sBody)
        {
            const auto* pField = Fields().Items().GetItemAt<StructFieldViewModel>(nIndex);
            Assert::IsNotNull(pField);
            Ensures(pField != nullptr);
            Assert::AreEqual(sBody, pField->GetRealNote());
        }

        void AssertPointerChain(gsl::index nIndex, const std::wstring& sOffset,
                         ra::data::ByteAddress nAddress, const std::wstring& sDescription,
                         const std::wstring& sValue)
        {
            const auto* pPointer = AddressChain().GetItemAt(nIndex);
            Assert::IsNotNull(pPointer, L"invalid index");
            Ensures(pPointer != nullptr);
            Assert::AreEqual(sOffset, pPointer->GetOffset(), L"sOffset");
            Assert::AreEqual(nAddress, pPointer->GetAddress(), L"nAddress");
            Assert::AreEqual(sDescription, pPointer->GetDescription(), L"sDescription");
            Assert::AreEqual(sValue, pPointer->GetCurrentValue(), L"sValue");
        }

        void AssertPointerChainAddressValid(gsl::index nIndex)
        {
            const auto* pPointer = AddressChain().GetItemAt(nIndex);
            Assert::IsNotNull(pPointer);
            Ensures(pPointer != nullptr);
            Assert::AreEqual(ra::ui::Color(0x00000000).ARGB, pPointer->GetRowColor().ARGB);
        }

        void AssertPointerChainAddressInvalid(gsl::index nIndex)
        {
            const auto* pPointer = AddressChain().GetItemAt(nIndex);
            Assert::IsNotNull(pPointer);
            Ensures(pPointer != nullptr);
            Assert::AreEqual(ra::ui::Color(0xFFFFFFC0).ARGB, pPointer->GetRowColor().ARGB);
        }

        void AssertPointerChainAddressNull(gsl::index nIndex)
        {
            const auto* pPointer = AddressChain().GetItemAt(nIndex);
            Assert::IsNotNull(pPointer);
            Ensures(pPointer != nullptr);
            Assert::AreEqual(ra::ui::Color(0xFFFFC0C0).ARGB, pPointer->GetRowColor().ARGB);
        }

        void AssertNote(ra::data::ByteAddress nAddress, const std::wstring& sExpectedNote)
        {
            const auto* pNote = mockGameContext.Assets().FindMemoryNotes()->FindNote(nAddress);
            Assert::IsNotNull(pNote);
            Ensures(pNote != nullptr);
            Assert::AreEqual(sExpectedNote, pNote->GetNote());
        }

        bool HasSelection() const { return Fields().HasSelection(); }
        bool HasSingleSelection() const { return Fields().HasSingleSelection(); }
        int GetSingleSelectionIndex() const { return Fields().GetSingleSelectionIndex(); }
    };


public:
    TEST_METHOD(TestInitialValues)
    {
        StructuredDataBrowserViewModelHarness inspector;

        Assert::AreEqual({ 0U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(), inspector.GetSelectedNodeNote());
        Assert::IsFalse(inspector.HasSelectedRootAddress());
    }

    TEST_METHOD(TestSetCurrentAddressWithNote)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.SetSelectedRootAddress({ 3U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({3U}, L"[32-bit pointer] Note on 3");

        Assert::AreEqual({ 3U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Note on 3"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 0U }, inspector.Fields().Items().Count());
        Assert::IsTrue(inspector.HasSelectedRootAddress());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({3U}, L"[32-bit pointer] Modified Note on 3");

        Assert::AreEqual(std::wstring(L"[32-bit pointer] Modified Note on 3"), inspector.GetSelectedNodeNote());
    }

    TEST_METHOD(TestSetCurrentAddressWithPointerNote)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Current HP\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());

        inspector.AssertField(0, 4, 16U, L"+0004", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 8, 20U, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");
    }

    TEST_METHOD(TestSetCurrentAddressWithMultiLinePointerNote)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Class\r\n"
            "1=Wizard\r\n"
            "2=Fighter\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());

        inspector.AssertField(0, 4, 16U, L"+0004", L"Class", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertFieldFullNote(0, L"[32-bit] Class\r\n1=Wizard\r\n2=Fighter");
        inspector.AssertField(1, 8, 20U, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");
        inspector.AssertFieldFullNote(1, L"[32-bit] Max HP");
    }

    TEST_METHOD(TestNoRootAddresses)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.mockGameContext.NotifyGameLoad();

        Assert::AreEqual({ 0U }, inspector.GetSelectedRootAddress());

        Assert::AreEqual({ 1U }, inspector.RootAddresses().Count());
        Assert::AreEqual(0, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"No pointer notes found"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
    }

    TEST_METHOD(TestRootAddresses)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({1U}, L"Simple note");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Current HP\r\n"
            L"+8: [32-bit] Max HP");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({8U}, L"Something here");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({16U},
            L"[32-bit pointer] Level data\r\n"
            L"+4: [32-bit] Current world\r\n"
            L"+8: [32-bit] Current stage");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({20U}, L"Read this");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({32U},
            L"[4x16 bytes] Inventory\r\n"
            L"+0: [32-bit] Item type\r\n"
            L"+4: [32-bit] Item quantity");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({120U},
            L"[40 bytes] Area data\r\n"
            L"+0: [32-bit] Width (in tiles)\r\n"
            L"+4: [32-bit] Height (in tiles)");

        inspector.mockGameContext.NotifyGameLoad();

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());

        Assert::AreEqual({4U}, inspector.RootAddresses().Count());
        Assert::AreEqual(4, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x0004 | Player data"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(16, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x0010 | Level data"), inspector.RootAddresses().GetItemAt(1)->GetLabel());
        Assert::AreEqual(32, inspector.RootAddresses().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"0x0020 | Inventory"), inspector.RootAddresses().GetItemAt(2)->GetLabel());
        Assert::AreEqual(120, inspector.RootAddresses().GetItemAt(3)->GetId());
        Assert::AreEqual(std::wstring(L"0x0078 | Area data"), inspector.RootAddresses().GetItemAt(3)->GetLabel());
    }

    TEST_METHOD(TestRootAddressesUpdateOnMemoryNoteChange)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({1U}, L"Simple note");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Current HP\r\n"
            L"+8: [32-bit] Max HP");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({8U}, L"Something here");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({16U},
            L"[32-bit pointer] Level data\r\n"
            L"+4: [32-bit] Current world\r\n"
            L"+8: [32-bit] Current stage");
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({20U}, L"Read this");

        inspector.mockGameContext.NotifyGameLoad();

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());

        Assert::AreEqual({2U}, inspector.RootAddresses().Count());
        Assert::AreEqual(4, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x0004 | Player data"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(16, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x0010 | Level data"), inspector.RootAddresses().GetItemAt(1)->GetLabel());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({12U},
            L"[32-bit pointer] New pointer");

        Assert::AreEqual({3U}, inspector.RootAddresses().Count());
        Assert::AreEqual(4, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x0004 | Player data"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(12, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x000c | New pointer"), inspector.RootAddresses().GetItemAt(1)->GetLabel());
        Assert::AreEqual(16, inspector.RootAddresses().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"0x0010 | Level data"), inspector.RootAddresses().GetItemAt(2)->GetLabel());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U}, L"Normal note");
        Assert::AreEqual({2U}, inspector.RootAddresses().Count());
        Assert::AreEqual(12, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x000c | New pointer"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(16, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x0010 | Level data"), inspector.RootAddresses().GetItemAt(1)->GetLabel());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({16U}, L"Wrong again");
        Assert::AreEqual({1U}, inspector.RootAddresses().Count());
        Assert::AreEqual(12, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x000c | New pointer"), inspector.RootAddresses().GetItemAt(0)->GetLabel());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({20U}, L"[32-bit pointer] Should be here instead");
        Assert::AreEqual({2U}, inspector.RootAddresses().Count());
        Assert::AreEqual(12, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x000c | New pointer"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(20, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x0014 | Should be here instead"), inspector.RootAddresses().GetItemAt(1)->GetLabel());

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({32U},
            L"[4x16 bytes] Inventory\r\n"
            L"+0: [32-bit] Item type\r\n"
            L"+4: [32-bit] Item quantity");
        Assert::AreEqual({ 3U }, inspector.RootAddresses().Count());
        Assert::AreEqual(12, inspector.RootAddresses().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"0x000c | New pointer"), inspector.RootAddresses().GetItemAt(0)->GetLabel());
        Assert::AreEqual(20, inspector.RootAddresses().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"0x0014 | Should be here instead"), inspector.RootAddresses().GetItemAt(1)->GetLabel());
        Assert::AreEqual(32, inspector.RootAddresses().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"0x0020 | Inventory"), inspector.RootAddresses().GetItemAt(2)->GetLabel());
    }

    TEST_METHOD(TestSelectedNode)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Row 1\r\n"
            L".+0x00: [8-bit] Column 1a\r\n"
            L".+0x04: [8-bit pointer] Column 1b\r\n"
            L"..+0x00: [8-bit] Column 1a\r\n"
            L".+0x08: [8-bit] Column 1c\r\n"
            L"+0x08: [8-bit pointer] Row 2\r\n"
            L"+0x10: [8-bit pointer] Row 3\r\n"
            L"+0x18: Generic data"
        );

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({5U}, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.Nodes().GetItemAt(0)->GetLabel());
        Assert::AreEqual(0x00000000, inspector.Nodes().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"+0000 | [8-bit pointer] Row 1"), inspector.Nodes().GetItemAt(1)->GetLabel());
        Assert::AreEqual(0x01000004, inspector.Nodes().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L" +0004 | [8-bit pointer] Column 1b"), inspector.Nodes().GetItemAt(2)->GetLabel());
        Assert::AreEqual(0x00000008, inspector.Nodes().GetItemAt(3)->GetId());
        Assert::AreEqual(std::wstring(L"+0008 | [8-bit pointer] Row 2"), inspector.Nodes().GetItemAt(3)->GetLabel());
        Assert::AreEqual(0x00000010, inspector.Nodes().GetItemAt(4)->GetId());
        Assert::AreEqual(std::wstring(L"+0010 | [8-bit pointer] Row 3"), inspector.Nodes().GetItemAt(4)->GetLabel());

        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({4U}, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x0CU, L"+0000", L"[pointer] Row 1", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"14");
        inspector.AssertField(1, 8, 0x14U, L"+0008", L"[pointer] Row 2", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"1c");
        inspector.AssertField(2, 16, 0x1CU, L"+0010", L"[pointer] Row 3", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"24");
        inspector.AssertField(3, 24, 0x24U, L"+0018", L"Generic data", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"44");

        Assert::AreEqual({1U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");

        inspector.SetSelectedNode(0x00000008);
        Assert::AreEqual(0x00000008, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Row 2"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({0U}, inspector.Fields().Items().Count());

        Assert::AreEqual({2U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0008", 0x14, L"Row 2", L"1c");

        inspector.SetSelectedNode(0x00000000);
        Assert::AreEqual(0x00000000, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Row 1"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({3U}, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x14U, L"+0000", L"Column 1a", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"28");
        inspector.AssertField(1, 4, 0x18U, L"+0004", L"[pointer] Column 1b", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"20");
        inspector.AssertField(2, 8, 0x1CU, L"+0008", L"Column 1c", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"36");

        Assert::AreEqual({2U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0000", 0x0C, L"Row 1", L"14");
    }

    TEST_METHOD(TestSelectedNodeArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 128> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        memory.at(0x0C) = 'H';
        memory.at(0x0D) = 'i';
        memory.at(0x4C) = 'M';
        memory.at(0x4D) = 'e';
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[4x32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quantity\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        );

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[4x32 bytes] Inventory"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 4U }, inspector.Nodes().Count());
        Assert::AreEqual(0x00000000, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"+0000 | [4x32 bytes] Inventory [0]"), inspector.Nodes().GetItemAt(0)->GetLabel());
        Assert::AreEqual(0x00000020, inspector.Nodes().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"+0020 | [4x32 bytes] Inventory [1]"), inspector.Nodes().GetItemAt(1)->GetLabel());
        Assert::AreEqual(0x00000040, inspector.Nodes().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"+0040 | [4x32 bytes] Inventory [2]"), inspector.Nodes().GetItemAt(2)->GetLabel());
        Assert::AreEqual(0x00000060, inspector.Nodes().GetItemAt(3)->GetId());
        Assert::AreEqual(std::wstring(L"+0060 | [4x32 bytes] Inventory [3]"), inspector.Nodes().GetItemAt(3)->GetLabel());

        Assert::AreEqual(0x00000000, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[4x32 bytes] Inventory"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 4U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x04U, L"+0000", L"Item type", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"12");
        inspector.AssertField(1, 4, 0x08U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(2, 6, 0x0AU, L"+0006", L"Item flags", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Hex, L"0000");
        inspector.AssertField(3, 8, 0x0CU, L"+0008", L"Item name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Hi");

        Assert::AreEqual({ 1U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"+0000", 0x04, L"Inventory [0]", L"");

        inspector.SetSelectedNode(0x00000040);
        Assert::AreEqual(0x00000040, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[4x32 bytes] Inventory"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 4U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0x40, 0x44U, L"+0000", L"Item type", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"76");
        inspector.AssertField(1, 0x44, 0x48U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"80");
        inspector.AssertField(2, 0x46, 0x4AU, L"+0006", L"Item flags", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Hex, L"0000");
        inspector.AssertField(3, 0x48, 0x4CU, L"+0008", L"Item name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Me");

        Assert::AreEqual({ 1U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"+0040", 0x44, L"Inventory [2]", L"");
    }

    TEST_METHOD(TestSelectedNodeNestedArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Stats\r\n"
            L"+0x08: [4x8-byte] Inventory\r\n"
            L"+|0x00: [32-bit] Item type\r\n"
            L"+|0x04: [16-bit] Item quantity\r\n"
            L"+|0x06: [16-bit] Item flags\r\n"
            L"..b0=Equipped\r\n"
            L"+0x28: Generic data"
        );

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 6U }, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.Nodes().GetItemAt(0)->GetLabel());
        Assert::AreEqual(0x00000000, inspector.Nodes().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"+0000 | [8-bit pointer] Stats"), inspector.Nodes().GetItemAt(1)->GetLabel());
        Assert::AreEqual(0x00000008, inspector.Nodes().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"+0008 | [4x8-byte] Inventory [0]"), inspector.Nodes().GetItemAt(2)->GetLabel());
        Assert::AreEqual(0x00000010, inspector.Nodes().GetItemAt(3)->GetId());
        Assert::AreEqual(std::wstring(L"+0010 | [4x8-byte] Inventory [1]"), inspector.Nodes().GetItemAt(3)->GetLabel());
        Assert::AreEqual(0x00000018, inspector.Nodes().GetItemAt(4)->GetId());
        Assert::AreEqual(std::wstring(L"+0018 | [4x8-byte] Inventory [2]"), inspector.Nodes().GetItemAt(4)->GetLabel());
        Assert::AreEqual(0x00000020, inspector.Nodes().GetItemAt(5)->GetId());
        Assert::AreEqual(std::wstring(L"+0020 | [4x8-byte] Inventory [3]"), inspector.Nodes().GetItemAt(5)->GetLabel());

        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x0CU, L"+0000", L"[pointer] Stats", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"14");
        inspector.AssertField(1, 8, 0x14U, L"+0008", L"[4x8-byte] Inventory", ra::data::Memory::Size::Array, ra::data::Memory::Format::Unknown, L"");
        inspector.AssertField(2, 40, 0x34U, L"+0028", L"Generic data", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"60");

        Assert::AreEqual({ 1U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");

        inspector.SetSelectedNode(0x00000008);
        Assert::AreEqual(0x00000008, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[4x8-byte] Inventory"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x14U, L"+0000", L"Item type", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"28");
        inspector.AssertField(1, 4, 0x18U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");
        inspector.AssertField(2, 6, 0x1AU, L"+0006", L"Item flags", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Hex, L"0000");

        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0008", 0x14, L"Inventory [0]", L"");

        inspector.SetSelectedNode(0x00000018);
        Assert::AreEqual(0x00000018, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[4x8-byte] Inventory"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0x10, 0x24U, L"+0000", L"Item type", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"44");
        inspector.AssertField(1, 0x14, 0x28U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"48");
        inspector.AssertField(2, 0x16, 0x2AU, L"+0006", L"Item flags", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Hex, L"0000");

        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0018", 0x24, L"Inventory [2]", L"");

        inspector.SetSelectedNode(0x00000000);
        Assert::AreEqual(0x00000000, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Stats"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 0U }, inspector.Fields().Items().Count());

        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0000", 0x0C, L"Stats", L"14");
    }

    TEST_METHOD(TestSelectedNodeStruct)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 128> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        memory.at(0x0C) = 'H';
        memory.at(0x0D) = 'i';
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quantity\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        );

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32 bytes] Inventory"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 1U }, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"+0000 | [32 bytes] Inventory"), inspector.Nodes().GetItemAt(0)->GetLabel());

        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[32 bytes] Inventory"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 4U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x04U, L"+0000", L"Item type", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"12");
        inspector.AssertField(1, 4, 0x08U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(2, 6, 0x0AU, L"+0006", L"Item flags", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Hex, L"0000");
        inspector.AssertField(3, 8, 0x0CU, L"+0008", L"Item name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Hi");

        Assert::AreEqual({ 1U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"+0000", 0x04, L"Inventory", L"");
    }


    TEST_METHOD(TestSelectedNodeNestedArrayWithBuffer)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 144> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[4x32 bytes] Character data\r\n"
            L"|0x00: [8-bit] Class\r\n"
            L"|0x08: [16 bytes] Stats\r\n"
            L"||0x00: Strength\r\n"
            L"||0x01: Dexterity"
        );

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[4x32 bytes] Character data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({ 8U }, inspector.Nodes().Count());
        Assert::AreEqual(0x00000000, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"+0000 | [4x32 bytes] Character data [0]"), inspector.Nodes().GetItemAt(0)->GetLabel());
        Assert::AreEqual(0x00000008, inspector.Nodes().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L" +0008 | [16 bytes] Stats"), inspector.Nodes().GetItemAt(1)->GetLabel());
        Assert::AreEqual(0x00000020, inspector.Nodes().GetItemAt(2)->GetId());
        Assert::AreEqual(std::wstring(L"+0020 | [4x32 bytes] Character data [1]"), inspector.Nodes().GetItemAt(2)->GetLabel());
        Assert::AreEqual(0x02000008, inspector.Nodes().GetItemAt(3)->GetId());
        Assert::AreEqual(std::wstring(L" +0008 | [16 bytes] Stats"), inspector.Nodes().GetItemAt(3)->GetLabel());
        Assert::AreEqual(0x00000040, inspector.Nodes().GetItemAt(4)->GetId());
        Assert::AreEqual(std::wstring(L"+0040 | [4x32 bytes] Character data [2]"), inspector.Nodes().GetItemAt(4)->GetLabel());
        Assert::AreEqual(0x04000008, inspector.Nodes().GetItemAt(5)->GetId());
        Assert::AreEqual(std::wstring(L" +0008 | [16 bytes] Stats"), inspector.Nodes().GetItemAt(5)->GetLabel());
        Assert::AreEqual(0x00000060, inspector.Nodes().GetItemAt(6)->GetId());
        Assert::AreEqual(std::wstring(L"+0060 | [4x32 bytes] Character data [3]"), inspector.Nodes().GetItemAt(6)->GetLabel());
        Assert::AreEqual(0x06000008, inspector.Nodes().GetItemAt(7)->GetId());
        Assert::AreEqual(std::wstring(L" +0008 | [16 bytes] Stats"), inspector.Nodes().GetItemAt(7)->GetLabel());

        inspector.SetSelectedNode(0x02000008);
        Assert::AreEqual(0x02000008, inspector.GetSelectedNode());

        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"+0020", 0x24, L"Character data [1]", L"");
        inspector.AssertPointerChain(1, L"+0008", 0x2C, L"Stats", L"");

        Assert::AreEqual(std::wstring(L"[16 bytes] Stats"), inspector.GetSelectedNodeNote());
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x2CU, L"+0000", L"Strength", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"52");
        inspector.AssertField(1, 1, 0x2DU, L"+0001", L"Dexterity", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"0");
    }

    TEST_METHOD(TestSelectedField)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Class\r\n"
            "1=Wizard\r\n"
            "2=Fighter\r\n"
            L"+8: [32-bit] Max HP\r\n"
            L"+12: [32-bit pointer] Inventory\r\n"
            L"++0: [16-bit] First item\r\n"
            L"++2: [16-bit] Second item");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());

        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        Assert::IsFalse(inspector.HasSelection());
        Assert::IsFalse(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::IsTrue(inspector.HasSelection());
        Assert::IsTrue(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(L"[32-bit] Class\r\n1=Wizard\r\n2=Fighter"), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::IsTrue(inspector.HasSelection());
        Assert::IsFalse(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(0)->SetSelected(false);
        Assert::IsTrue(inspector.HasSelection());
        Assert::IsTrue(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(1)->SetSelected(false);
        Assert::IsFalse(inspector.HasSelection());
        Assert::IsFalse(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::IsTrue(inspector.HasSelection());
        Assert::IsTrue(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());

        inspector.SetSelectedNode(0x0000000C);
        Assert::AreEqual({2U}, inspector.Fields().Items().Count());
        Assert::IsFalse(inspector.HasSelection());
        Assert::IsFalse(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(), inspector.GetCurrentFieldNote());

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::IsTrue(inspector.HasSelection());
        Assert::IsTrue(inspector.HasSingleSelection());
        Assert::AreEqual(std::wstring(L"[16-bit] Second item"), inspector.GetCurrentFieldNote());
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteSimple)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[32-bit] Current HP");
        Assert::AreEqual(std::wstring(L"[32-bit] Current HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        inspector.AssertNote({4U}, std::wstring(L"[32-bit pointer] Player data\r\n+0x08: [32-bit] Current HP"));
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteMultiline)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Class\r\n"
            "1=Wizard\r\n"
            "2=Fighter\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 4, 16, L"+0004", L"Class", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[32-bit] Class\r\n1=Wizard\r\n2=Fighter"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[32-bit] Class\r\n1=Mage\r\n2=Fighter");
        Assert::AreEqual(std::wstring(L"[32-bit] Class\r\n1=Mage\r\n2=Fighter"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 4, 16, L"+0004", L"Class", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");

        inspector.AssertNote({4U}, std::wstring(L"[32-bit pointer] Player data\r\n+0x04: [32-bit] Class\r\n1=Mage\r\n2=Fighter\r\n+0x08: [32-bit] Max HP"));
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteNested)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP\r\n"//\r\n"
            L"+12: [32-bit pointer] Inventory\r\n"
            L"++8: [16-bit] First item\r\n"
            L"++10: [16-bit] Second item");
        inspector.SetSelectedRootAddress({4U});
        inspector.SetSelectedNode(0x0000000C);

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 32, L"+0008", L"First item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] First item"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[16-bit] 1st item");
        Assert::AreEqual(std::wstring(L"[16-bit] 1st item"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 32, L"+0008", L"1st item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");

        inspector.AssertNote({4U}, std::wstring(L"[32-bit pointer] Player data\r\n+0x08: [32-bit] Max HP\r\n+0x0C: [32-bit pointer] Inventory\r\n"
                                                L"++0x08: [16-bit] 1st item\r\n++0x0A: [16-bit] Second item"));
    }

    TEST_METHOD(TestUpdateFieldNoteSize)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP\r\n"
            L"+12: [32-bit] Current HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());

        // update size via current note
        inspector.SetCurrentFieldNote(L"[16-bit] Max HP");
        Assert::AreEqual(std::wstring(L"[16-bit] Max HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"20");
        inspector.AssertField(1, 12, 24, L"+000c", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"24");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [16-bit] Max HP\r\n"
            L"+0x0C: [32-bit] Current HP"));

        // update size via field row (selected row)
        inspector.Fields().Items().GetItemAt(0)->SetSize(ra::data::Memory::Size::TwentyFourBit);
        Assert::AreEqual(std::wstring(L"[24-bit] Max HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::TwentyFourBit, ra::data::Memory::Format::Dec, L"20");
        inspector.AssertField(1, 12, 24, L"+000c", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"24");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [24-bit] Max HP\r\n"
            L"+0x0C: [32-bit] Current HP"));

        // update size via field row (unselected row)
        inspector.Fields().Items().GetItemAt(1)->SetSize(ra::data::Memory::Size::TwentyFourBit);
        Assert::AreEqual(std::wstring(L"[24-bit] Max HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::TwentyFourBit, ra::data::Memory::Format::Dec, L"20");
        inspector.AssertField(1, 12, 24, L"+000c", L"Current HP", ra::data::Memory::Size::TwentyFourBit, ra::data::Memory::Format::Dec, L"24");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [24-bit] Max HP\r\n"
            L"+0x0C: [24-bit] Current HP"));
    }

    TEST_METHOD(TestUpdateFieldNoteTextSize)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;
        memory.at(12) = 'N';
        memory.at(13) = 'a';
        memory.at(14) = 'm';
        memory.at(15) = 'e';
        memory.at(16) = '2';
        memory.at(17) = 0;

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+0: [8-byte ASCII] Name\r\n"
            L"+12: [32-bit] Current HP");

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 0, 12, L"+0000", L"Name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Name2");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[8-byte ASCII] Name"), inspector.GetCurrentFieldNote());

        // update size via current note
        inspector.SetCurrentFieldNote(L"[10-byte ASCII] Name");
        Assert::AreEqual(std::wstring(L"[10-byte ASCII] Name"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 0, 12, L"+0000", L"Name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Name2");
        inspector.AssertField(1, 12, 24, L"+000c", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"24");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x00: [10-byte ASCII] Name\r\n"
            L"+0x0C: [32-bit] Current HP"));
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 128> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[4x32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quantity\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        );
        inspector.SetSelectedRootAddress({ 4U });
        inspector.SetSelectedNode(0x00000040);

        Assert::AreEqual(0x00000040, inspector.GetSelectedNode());
        Assert::AreEqual({ 4U }, inspector.Fields().Items().Count());
        inspector.AssertField(1, 0x44, 0x48U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"80");
        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] Item quantity"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[16-bit] Item quality");
        inspector.AssertNote({ 4U }, std::wstring(
            L"[4x32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quality\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        ));

        Assert::AreEqual(std::wstring(L"[16-bit] Item quality"), inspector.GetCurrentFieldNote());
        inspector.AssertField(1, 0x44, 0x48U, L"+0004", L"Item quality", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"80");
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteNestedArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Stats\r\n"
            L"+0x08: [4x8-byte] Inventory\r\n"
            L"+|0x00: [32-bit] Item type\r\n"
            L"+|0x04: [16-bit] Item quantity\r\n"
            L"+|0x06: [16-bit] Item flags\r\n"
            L"..b0=Equipped\r\n"
            L"+0x28: Generic data"
        );
        inspector.SetSelectedRootAddress({ 4U });
        inspector.SetSelectedNode(0x00000018);

        Assert::AreEqual(0x00000018, inspector.GetSelectedNode());
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(1, 0x14, 0x28U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"48");
        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] Item quantity"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[16-bit] Item quality");
        inspector.AssertNote({ 4U }, std::wstring(
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Stats\r\n"
            L"+0x08: [4x8 bytes] Inventory\r\n"
            L"+|0x00: [32-bit] Item type\r\n"
            L"+|0x04: [16-bit] Item quality\r\n" // <!--
            L"+|0x06: [16-bit] Item flags\r\n"
            L"..b0=Equipped\r\n"
            L"+0x28: Generic data"
        ));

        Assert::AreEqual(std::wstring(L"[16-bit] Item quality"), inspector.GetCurrentFieldNote());
        inspector.AssertField(1, 0x14, 0x28U, L"+0004", L"Item quality", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"48");
    }

    TEST_METHOD(TestUpdateCurrentFieldNoteStruct)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 128> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quantity\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        );
        inspector.SetSelectedRootAddress({ 4U });

        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.GetSelectedNode());
        Assert::AreEqual({ 4U }, inspector.Fields().Items().Count());
        inspector.AssertField(1, 4, 0x08U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] Item quantity"), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[16-bit] Item quality");
        inspector.AssertNote({ 4U }, std::wstring(
            L"[32 bytes] Inventory\r\n"
            L"|0x00: [32-bit] Item type\r\n"
            L"|0x04: [16-bit] Item quality\r\n"
            L"|0x06: [16-bit] Item flags\r\n"
            L"b0=Equipped\r\n"
            L"|0x08: [24-byte ASCII] Item name"
        ));

        Assert::AreEqual(std::wstring(L"[16-bit] Item quality"), inspector.GetCurrentFieldNote());
        inspector.AssertField(1, 4, 0x08U, L"+0004", L"Item quality", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
    }

    TEST_METHOD(TestUpdateFieldConvertToPointer)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({ 1U }, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.Nodes().GetItemAt(0)->GetLabel());

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());

        // convert to pointer by updating current note
        inspector.SetCurrentFieldNote(L"[32-bit pointer] Max HP");
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Max HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"[pointer] Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Hex, L"00000014");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [32-bit pointer] Max HP"));

        Assert::AreEqual({ 2U }, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.Nodes().GetItemAt(0)->GetLabel());
        Assert::AreEqual(0x00000008, inspector.Nodes().GetItemAt(1)->GetId());
        Assert::AreEqual(std::wstring(L"+0008 | [32-bit pointer] Max HP"), inspector.Nodes().GetItemAt(1)->GetLabel());

        // convert back to non-pointer by updating current note
        inspector.SetCurrentFieldNote(L"[32-bit] Max HP");
        Assert::AreEqual(std::wstring(L"[32-bit] Max HP"), inspector.GetCurrentFieldNote());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [32-bit] Max HP"));

        Assert::AreEqual({ 1U }, inspector.Nodes().Count());
        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.Nodes().GetItemAt(0)->GetId());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.Nodes().GetItemAt(0)->GetLabel());
    }

    TEST_METHOD(TestUpdateCurrentFieldOffsetSimple)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 20, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        auto* pField = inspector.Fields().Items().GetItemAt<StructuredDataBrowserViewModel::StructFieldViewModel>(0);
        Expects(pField != nullptr);
        pField->SetOffset(L"+000c");

        Assert::AreEqual(std::wstring(L"+000c"), pField->GetOffset());
        inspector.AssertField(0, 12, 24, L"+000c", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"24");

        inspector.AssertNote({4U}, std::wstring(L"[32-bit pointer] Player data\r\n+0x0C: [32-bit] Max HP"));
    }

    TEST_METHOD(TestUpdateCurrentFieldOffsetNested)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP\r\n" //\r\n"
            L"+12: [32-bit pointer] Inventory\r\n"
            L"++8: [16-bit] First item\r\n"
            L"++10: [16-bit] Second item");
        inspector.SetSelectedRootAddress({4U});
        inspector.SetSelectedNode(0x0000000C);

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 32, L"+0008", L"First item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");

        // position does not change
        auto* pField = inspector.Fields().Items().GetItemAt<StructuredDataBrowserViewModel::StructFieldViewModel>(0);
        Expects(pField != nullptr);
        pField->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] First item"), inspector.GetCurrentFieldNote());
        pField->SetOffset(L"4");
        Assert::AreEqual(0, inspector.GetSingleSelectionIndex());

        Assert::AreEqual(std::wstring(L"+0004"), pField->GetOffset());
        inspector.AssertField(0, 4, 28, L"+0004", L"First item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"28");

        inspector.AssertNote(
            {4U}, std::wstring(
                      L"[32-bit pointer] Player data\r\n+0x08: [32-bit] Max HP\r\n+0x0C: [32-bit pointer] Inventory\r\n"
                      L"++0x04: [16-bit] First item\r\n++0x0A: [16-bit] Second item"));

        // position does change
        pField = inspector.Fields().Items().GetItemAt<StructuredDataBrowserViewModel::StructFieldViewModel>(0);
        Expects(pField != nullptr);
        pField->SetOffset(L"10");
        Assert::AreEqual(1, inspector.GetSingleSelectionIndex());

        Assert::AreEqual(std::wstring(L"+0010"), pField->GetOffset());
        inspector.AssertField(1, 16, 40, L"+0010", L"First item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"40");

        inspector.AssertNote(
            {4U}, std::wstring(
                      L"[32-bit pointer] Player data\r\n+0x08: [32-bit] Max HP\r\n+0x0C: [32-bit pointer] Inventory\r\n"
                      L"++0x0A: [16-bit] Second item\r\n++0x10: [16-bit] First item"));
    }

    TEST_METHOD(TestCopyDefinition)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Row 1\r\n"
            L".+0x00: [8-bit] Column 1a\r\n"
            L".+0x04: [8-bit pointer] Column 1b\r\n"
            L"..+0x00: [8-bit] Column 1a\r\n"
            L".+0x08: [8-bit] Column 1c\r\n"
            L"+0x08: [8-bit pointer] Row 2\r\n"
            L"+0x10: [8-bit pointer] Row 3\r\n"
            L"+0x18: Generic data"
        );

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());

        Assert::AreEqual(StructuredDataBrowserViewModel::StructureNodeViewModel::RootNodeId, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Player data"), inspector.GetSelectedNodeNote());
        inspector.AssertField(1, 8, 0x14U, L"+0008", L"[pointer] Row 2", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Hex, L"1c");

        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(), inspector.mockClipboard.GetText());

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(L"I:0xH0004_0xH0008=28"), inspector.mockClipboard.GetText());

        inspector.SetSelectedNode(0x01000004);
        Assert::AreEqual(0x01000004, inspector.GetSelectedNode());
        Assert::AreEqual(std::wstring(L"[8-bit pointer] Column 1b"), inspector.GetSelectedNodeNote());
        inspector.AssertField(0, 0, 0x20U, L"+0000", L"Column 1a", ra::data::Memory::Size::EightBit, ra::data::Memory::Format::Dec, L"40");
        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(), inspector.mockClipboard.GetText());

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(L"I:0xH0004_I:0xH0000_I:0xH0004_0xH0000=40"), inspector.mockClipboard.GetText());
    }

    TEST_METHOD(TestCopyDefinitionArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 4; i < memory.size(); i += 4)
            memory.at(i) = i + 8;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.SetSelectedRootAddress({ 4U });
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[8-bit pointer] Player data\r\n"
            L"+0x00: [8-bit pointer] Stats\r\n"
            L"+0x08: [4x8-byte] Inventory\r\n"
            L"+|0x00: [32-bit] Item type\r\n"
            L"+|0x04: [16-bit] Item quantity\r\n"
            L"+|0x06: [16-bit] Item flags\r\n"
            L"..b0=Equipped\r\n"
            L"+0x28: Generic data"
        );

        inspector.SetSelectedNode(0x00000008);
        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0008", 0x14, L"Inventory [0]", L"");
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(1, 4, 0x18U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");
        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);

        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(L"I:0xH0004_0x 000c=32"), inspector.mockClipboard.GetText());

        inspector.SetSelectedNode(0x00000018);
        Assert::AreEqual({ 2U }, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0c");
        inspector.AssertPointerChain(1, L"+0018", 0x24, L"Inventory [2]", L"");
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(1, 0x14, 0x28U, L"+0004", L"Item quantity", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"48");
        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);

        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(L"I:0xH0004_0x 001c=48"), inspector.mockClipboard.GetText());
    }

    TEST_METHOD(TestCopyDefinitionPointerInArray)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 0x110> memory = {};
        memory.at(0x0100) = 0x04;
        memory.at(0x0004) = 0x08;
        memory.at(0x0010) = 0x30;
        memory.at(0x0014) = 0x40;
        memory.at(0x0034) = 0x11;
        memory.at(0x0044) = 0x33;
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({0x0100U},
            L"[32-bit pointer] Base Pointer\r\n"
            L"+0x00: [32-bit] Pointer to Array of Node Pointers\r\n"
            L"++0x08: [10x4 bytes] Array of Node Pointers\r\n"
            L"++|0x00: [32-bit] Pointer to Node\r\n"
            L"++|+0x04: [8-bit] Flag");
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();
        inspector.SetSelectedRootAddress({0x0100U});

        inspector.SetSelectedNode(0x04000000);

        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        inspector.CopyDefinition();
        Assert::AreEqual(std::wstring(L"I:0xX0100_I:0xX0000_I:0xX000c_0xH0004=51"),
            inspector.mockClipboard.GetText());
    }

    TEST_METHOD(TestDoFrame)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.SetSelectedRootAddress({4U});
        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit] Current HP\r\n"
            L"+8: [32-bit] Max HP");

        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        Assert::AreEqual({2U}, inspector.Fields().Items().Count());
        inspector.AssertField(0, 4, 16U, L"+0004", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 8, 20U, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"20");

        Assert::AreEqual({1U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0000000c");

        // data changes
        memory.at(17) = 1;
        memory.at(20) = 99;
        inspector.DoFrame();
        inspector.AssertField(0, 4, 16U, L"+0004", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"272");
        inspector.AssertField(1, 8, 20U, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"99");

        Assert::AreEqual({1U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0000000c");

        // pointer changes
        memory.at(4) = 13;
        inspector.DoFrame();
        inspector.AssertField(0, 4, 17U, L"+0004", L"Current HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"1660944385");
        inspector.AssertField(1, 8, 21U, L"+0008", L"Max HP", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"402653184");

        Assert::AreEqual({1U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0000000d");
    }

    TEST_METHOD(TestDoFrameNested)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        inspector.mockConsoleContext.AddMemoryRegion(0x00, 0x3F, ra::data::MemoryRegion::Type::SystemRAM);
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({4U},
            L"[32-bit pointer] Player data\r\n"
            L"+4: [32-bit pointer] 1st player\r\n"
            L"++8: [32-bit pointer] Health\r\n"
            L"+++0: [32-bit] Current HP\r\n"
            L"+++8: [32-bit] Max HP");

        memory.at(0x0004) = 0x0C;
        memory.at(0x0008) = 0x08;
        memory.at(0x000C) = 0x30;
        memory.at(0x0010) = 0x34;
        memory.at(0x0038) = 0x24;
        memory.at(0x003C) = 0x20;
        memory.at(0x0020) = 0x56;
        memory.at(0x0024) = 0x60;
        memory.at(0x0028) = 0x64;

        // update pointer values in note
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();

        inspector.SetSelectedRootAddress({4U});
        Assert::AreEqual({4U}, inspector.GetSelectedRootAddress());
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Player data"), inspector.GetSelectedNodeNote());

        inspector.SetSelectedNode(0x01000008);
        Assert::AreEqual(std::wstring(L"[32-bit pointer] Health"), inspector.GetSelectedNodeNote());

        // all pointers are good
        Assert::AreEqual({2U}, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 0x20U, L"+0000", L"Current HP", // 20+00=20 (0x56 => 86)
            ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"86");
        inspector.AssertField(1, 8, 0x28U, L"+0008", L"Max HP",     // 20+08=28 (0x64 => 100)
            ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"100");

        Assert::AreEqual({3U}, inspector.AddressChain().Count());
        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0000000c");     //    04    (0C)
        inspector.AssertPointerChain(1, L"+0004", 0x10, L"1st player", L"00000034"); // 0C+04=10 (34)
        inspector.AssertPointerChain(2, L" +0008", 0x3C, L"Health", L"00000020");    // 34+08=3C (20)
        inspector.AssertPointerChainAddressValid(0);
        inspector.AssertPointerChainAddressValid(1);
        inspector.AssertPointerChainAddressValid(2);

        // second level is null
        memory.at(0x0010) = 0x00;
        inspector.DoFrame();

        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"0000000c");     //    04    (0C)
        inspector.AssertPointerChain(1, L"+0004", 0x10, L"1st player", L"00000000"); // 0C+04=10 (00)
        inspector.AssertPointerChain(2, L" +0008", 0x08, L"Health", L"00000008");    // 00+08=08 (08)
        inspector.AssertPointerChainAddressValid(0);
        inspector.AssertPointerChainAddressNull(1);
        inspector.AssertPointerChainAddressValid(2);
        inspector.AssertField(0, 0, 0x08U, L"+0000", L"Current HP", // 08+00=08 (08)
                              ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"8");
        inspector.AssertField(1, 8, 0x10U, L"+0008", L"Max HP",     // 08+08=10 (00)
                              ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"0");
        
        // third level is out of range
        memory.at(0x0004) = 0x20;
        inspector.DoFrame();

        inspector.AssertPointerChain(0, L"", 0x04, L"Player data", L"00000020");     //    04    (20)
        inspector.AssertPointerChain(1, L"+0004", 0x24, L"1st player", L"00000060"); // 20+04=24 (60)
        inspector.AssertPointerChain(2, L" +0008", 0x68, L"Health", L"00000000");    // 60+08=68 (00)
        inspector.AssertPointerChainAddressValid(0);
        inspector.AssertPointerChainAddressInvalid(1);
        inspector.AssertPointerChainAddressNull(2);
        inspector.AssertField(0, 0, 0x00U, L"+0000", L"Current HP", // 00+00=00 (00)
                              ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"0");
        inspector.AssertField(1, 8, 0x08U, L"+0008", L"Max HP",     // 00+08=08 (08)
                              ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"8");
    }

    TEST_METHOD(TestNewFieldEmpty)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockConsoleContext.SetId(ConsoleID::PlayStation);
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        inspector.mockConsoleContext.AddMemoryRegion(0x00, 0x3F, ra::data::MemoryRegion::Type::SystemRAM);
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n");

        memory.at(0x0004) = 0x0C;
        memory.at(0x000C) = 0x10;
        memory.at(0x0011) = 0x01;
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();

        inspector.SetSelectedRootAddress({ 4U });
        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual({ 0U }, inspector.Fields().Items().Count());

        inspector.NewField();
        Assert::AreEqual({ 1U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 12, L"+0000", L"", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");

        inspector.NewField();
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 12, L"+0000", L"", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 4, 16, L"+0004", L"", ra::data::Memory::Size::ThirtyTwoBit, ra::data::Memory::Format::Dec, L"256");

        // note should not be updated until description or offset changed
        inspector.AssertNote({ 4U }, std::wstring(L"[32-bit pointer] Player data\r\n"));
    }

    TEST_METHOD(TestNewFieldEmptyBigEndian)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockConsoleContext.SetId(ConsoleID::GameCube);
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        inspector.mockConsoleContext.AddMemoryRegion(0x00, 0x3F, ra::data::MemoryRegion::Type::SystemRAM);
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit BE pointer] Player data\r\n");

        memory.at(0x0007) = 0x0C;
        memory.at(0x000F) = 0x10;
        memory.at(0x0012) = 0x01;
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();

        inspector.SetSelectedRootAddress({ 4U });
        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual({ 0U }, inspector.Fields().Items().Count());

        inspector.NewField();
        Assert::AreEqual({ 1U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 12, L"+0000", L"", ra::data::Memory::Size::ThirtyTwoBitBigEndian, ra::data::Memory::Format::Dec, L"16");

        inspector.NewField();
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 0, 12, L"+0000", L"", ra::data::Memory::Size::ThirtyTwoBitBigEndian, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 4, 16, L"+0004", L"", ra::data::Memory::Size::ThirtyTwoBitBigEndian, ra::data::Memory::Format::Dec, L"256");
    }

    TEST_METHOD(TestNewFieldSized)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockConsoleContext.SetId(ConsoleID::PlayStation2);
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        inspector.mockConsoleContext.AddMemoryRegion(0x00, 0x3F, ra::data::MemoryRegion::Type::SystemRAM);
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+8: [16-bit] Current HP\r\n");

        memory.at(0x0004) = 0x0C;
        memory.at(0x0014) = 0x10;
        memory.at(0x0016) = 0x16;
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();

        inspector.SetSelectedRootAddress({ 4U });
        inspector.DoFrame();
        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual({ 1U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");

        inspector.NewField();
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 10, 22, L"+000a", L"", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"22");

        // note should not be updated until description or offset changed
        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+8: [16-bit] Current HP\r\n"));

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit]"), inspector.GetCurrentFieldNote());
        inspector.SetCurrentFieldNote(L"[16-bit] Max HP");
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 10, 22, L"+000a", L"Max HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"22");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [16-bit] Current HP\r\n"
            L"+0x0A: [16-bit] Max HP"));
    }

    TEST_METHOD(TestNewFieldText)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockConsoleContext.SetId(ConsoleID::PlayStation2);
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        inspector.mockConsoleContext.AddMemoryRegion(0x00, 0x3F, ra::data::MemoryRegion::Type::SystemRAM);
        inspector.mockEmulatorContext.MockMemory(memory);

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+8: [16-bit] Current HP");

        memory.at(0x0004) = 0x0C;
        memory.at(0x0014) = 0x10;
        memory.at(0x0016) = 'B';
        memory.at(0x0017) = 'o';
        memory.at(0x0018) = 'b';
        inspector.mockGameContext.Assets().FindMemoryNotes()->DoFrame();

        inspector.SetSelectedRootAddress({ 4U });
        inspector.DoFrame();
        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        Assert::AreEqual({ 1U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");

        // Initial field size is copied from the last field
        inspector.NewField();
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 10, 22, L"+000a", L"", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"28482");

        // Note should not be updated until description or offset is changed
        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+8: [16-bit] Current HP"));

        inspector.Fields().Items().GetItemAt(1)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit]"), inspector.GetCurrentFieldNote());
        inspector.Fields().Items().GetItemAt(1)->SetSize(ra::data::Memory::Size::Text);
        Assert::AreEqual(std::wstring(L"[8-byte ASCII] "), inspector.GetCurrentFieldNote());

        inspector.SetCurrentFieldNote(L"[8-byte ASCII] Name");
        Assert::AreEqual({ 2U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 10, 22, L"+000a", L"Name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Bob");

        inspector.AssertNote({ 4U }, std::wstring(
            L"[32-bit pointer] Player data\r\n"
            L"+0x08: [16-bit] Current HP\r\n"
            L"+0x0A: [8-byte ASCII] Name"));

        inspector.NewField();
        Assert::AreEqual({ 3U }, inspector.Fields().Items().Count());
        inspector.AssertField(0, 8, 20, L"+0008", L"Current HP", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"16");
        inspector.AssertField(1, 10, 22, L"+000a", L"Name", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"Bob");
        inspector.AssertField(2, 18, 30, L"+0012", L"", ra::data::Memory::Size::Text, ra::data::Memory::Format::Dec, L"");

        inspector.Fields().Items().GetItemAt(1)->SetSelected(false);
        inspector.Fields().Items().GetItemAt(0)->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] Current HP"), inspector.GetCurrentFieldNote());
        inspector.Fields().Items().GetItemAt(0)->SetSize(ra::data::Memory::Size::Text);
        Assert::AreEqual(std::wstring(L"[2-byte ASCII] Current HP"), inspector.GetCurrentFieldNote());
        Assert::AreEqual(ra::data::Memory::Size::Text, inspector.Fields().Items().GetItemAt(0)->GetSize());
    }

    TEST_METHOD(TestRemoveSelectedField)
    {
        StructuredDataBrowserViewModelHarness inspector;
        inspector.mockGameContext.SetGameId(1);
        inspector.mockGameContext.NotifyActiveGameChanged(); // enable note support

        std::array<uint8_t, 64> memory = {};
        for (uint8_t i = 8; i < memory.size(); i += 4)
            memory.at(i) = i;
        inspector.mockEmulatorContext.MockMemory(memory);
        memory.at(4) = 12;

        inspector.mockGameContext.Assets().FindMemoryNotes()->SetNote({ 4U },
            L"[32-bit pointer] Player data\r\n"
            L"+8: [32-bit] Max HP\r\n" //\r\n"
            L"+12: [32-bit pointer] Inventory\r\n"
            L"++8: [16-bit] First item\r\n"
            L"++10: [16-bit] Second item");
        inspector.SetSelectedRootAddress({ 4U });
        inspector.SetSelectedNode(0x0000000C);

        Assert::AreEqual({ 4U }, inspector.GetSelectedRootAddress());
        inspector.AssertField(0, 8, 32, L"+0008", L"First item", ra::data::Memory::Size::SixteenBit, ra::data::Memory::Format::Dec, L"32");

        // position does not change
        auto* pField = inspector.Fields().Items().GetItemAt<StructuredDataBrowserViewModel::StructFieldViewModel>(0);
        Expects(pField != nullptr);
        pField->SetSelected(true);
        Assert::AreEqual(std::wstring(L"[16-bit] First item"), inspector.GetCurrentFieldNote());
        inspector.RemoveSelectedField();

        Assert::AreEqual({ 1U }, inspector.Fields().Items().Count());
        Assert::IsFalse(inspector.Fields().HasSelection());

        inspector.AssertNote(
            { 4U }, std::wstring(
                L"[32-bit pointer] Player data\r\n"
                L"+0x08: [32-bit] Max HP\r\n"
                L"+0x0C: [32-bit pointer] Inventory\r\n"
                L"++0x0A: [16-bit] Second item"));
    }

};

} // namespace tests
} // namespace viewmodels
} // namespace ui
} // namespace ra
