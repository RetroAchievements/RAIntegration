#include "MemoryInspectorViewModel.hh"

#include "data\context\GameContext.hh"
#include "data\models\ArrayMemoryNoteModel.hh"
#include "data\models\PointerMemoryNoteModel.hh"
#include "data\models\StructuredMemoryNoteModel.hh"
#include "data\util\AchievementLogicSerializer.hh"

#include "services\IConfiguration.hh"
#include "services\ServiceLocator.hh"

#include "ui\viewmodels\AssetUploadViewModel.hh"
#include "ui\viewmodels\MessageBoxViewModel.hh"
#include "ui\viewmodels\WindowManager.hh"

#include "util\Strings.hh"

namespace ra {
namespace ui {
namespace viewmodels {

const IntModelProperty MemoryInspectorViewModel::CurrentAddressProperty("MemoryInspectorViewModel", "CurrentAddress", 0);
const StringModelProperty MemoryInspectorViewModel::CurrentAddressTextProperty("MemoryInspectorViewModel", "CurrentAddressText", L"0x0000");
const StringModelProperty MemoryInspectorViewModel::CurrentAddressNoteProperty("MemoryInspectorViewModel", "CurrentAddressNote", L"");
const StringModelProperty MemoryInspectorViewModel::CurrentAddressBitsProperty("MemoryInspectorViewModel", "CurrentAddressBits", L"0 0 0 0 0 0 0 0");
const IntModelProperty MemoryInspectorViewModel::CurrentAddressValueProperty("MemoryInspectorViewModel", "CurrentAddressValue", 0);
const BoolModelProperty MemoryInspectorViewModel::CanModifyNotesProperty("MemoryInspectorViewModel", "CanModifyNotes", true);
const BoolModelProperty MemoryInspectorViewModel::CurrentBitsVisibleProperty("MemoryInspectorViewModel", "CurrentBitsVisibleProperty", true);
const BoolModelProperty MemoryInspectorViewModel::CanEditCurrentAddressNoteProperty("MemoryInspectorViewModel", "CanEditCurrentAddressNote", true);
const BoolModelProperty MemoryInspectorViewModel::CanRevertCurrentAddressNoteProperty("MemoryInspectorViewModel", "CanRevertCurrentAddressNote", false);
const BoolModelProperty MemoryInspectorViewModel::CanPublishCurrentAddressNoteProperty("MemoryInspectorViewModel", "CanPublishCurrentAddressNote", false);
const BoolModelProperty MemoryInspectorViewModel::IsCurrentAddressNoteReadOnlyProperty("MemoryInspectorViewModel", "IsCurrentAddressNoteReadOnly", false);

MemoryInspectorViewModel::MemoryInspectorViewModel()
{
    SetWindowTitle(L"Memory Inspector [no game loaded]");

    m_pViewer.AddNotifyTarget(*this);

    SetValue(CanModifyNotesProperty, false);
    SetValue(CanEditCurrentAddressNoteProperty, false);
}

void MemoryInspectorViewModel::InitializeNotifyTargets()
{
    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    pGameContext.AddNotifyTarget(*this);

    m_pSearch.InitializeNotifyTargets();
    m_pViewer.InitializeNotifyTargets();
}

void MemoryInspectorViewModel::DoFrame()
{
    m_pSearch.DoFrame();
    m_pViewer.DoFrame();

    const auto nAddress = GetCurrentAddress();
    const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();
    const auto nValue = pMemoryContext.ReadMemoryByte(nAddress);
    SetValue(CurrentAddressValueProperty, nValue);
}

void MemoryInspectorViewModel::OnValueChanged(const IntModelProperty::ChangeArgs& args)
{
    if (args.Property == CurrentAddressValueProperty)
    {
        if ((args.tNewValue ^ args.tOldValue) & 0xFF)
        {
            SetValue(CurrentAddressBitsProperty, ra::util::String::Printf(L"%d %d %d %d %d %d %d %d",
                (args.tNewValue & 0x80) >> 7,
                (args.tNewValue & 0x40) >> 6,
                (args.tNewValue & 0x20) >> 5,
                (args.tNewValue & 0x10) >> 4,
                (args.tNewValue & 0x08) >> 3,
                (args.tNewValue & 0x04) >> 2,
                (args.tNewValue & 0x02) >> 1,
                (args.tNewValue & 0x01)));
        }
    }
    else if (args.Property == CurrentAddressProperty && !m_bSyncingAddress)
    {
        m_bSyncingAddress = true;
        const auto nAddress = static_cast<ra::data::ByteAddress>(args.tNewValue);
        const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();
        SetValue(CurrentAddressTextProperty, pMemoryContext.FormatAddress(nAddress));
        m_bSyncingAddress = false;

        OnCurrentAddressChanged(nAddress);
    }

    WindowViewModelBase::OnValueChanged(args);
}

void MemoryInspectorViewModel::OnViewModelIntValueChanged(const IntModelProperty::ChangeArgs& args)
{
    if (args.Property == MemoryViewerViewModel::AddressProperty)
        SetValue(CurrentAddressProperty, args.tNewValue);
    else if (args.Property == MemoryViewerViewModel::SizeProperty)
        SetValue(CurrentBitsVisibleProperty, ra::itoe<ra::data::Memory::Size>(args.tNewValue) == ra::data::Memory::Size::EightBit);
}

void MemoryInspectorViewModel::OnValueChanged(const StringModelProperty::ChangeArgs& args)
{
    if (args.Property == CurrentAddressTextProperty && !m_bSyncingAddress)
    {
        const auto nAddress = ra::data::Memory::ParseAddress(args.tNewValue);

        // ignore change event for current address so text field is not modified
        m_bSyncingAddress = true;
        SetCurrentAddress(nAddress);
        m_bSyncingAddress = false;

        OnCurrentAddressChanged(nAddress);
    }
    else if (args.Property == CurrentAddressNoteProperty && !m_bSyncingMemoryNote)
    {
        auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
        auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
        if (pMemoryNotes != nullptr)
        {
            const auto nAddress = GetCurrentAddress();
            pMemoryNotes->SetNote(nAddress, args.tNewValue);

            // don't immediately save. the user may make further changes, or be about
            // to publish. instead, set a flag to do the save when the address changes.
            if (m_nUncommittedNoteAddress != nAddress)
            {
                m_nUncommittedNoteAddress = nAddress;
                m_sOriginalNoteValue = args.tOldValue;
            }

            UpdateNoteButtons();
        }
    }

    WindowViewModelBase::OnValueChanged(args);
}

void MemoryInspectorViewModel::SaveUncommittedNote()
{
    if (m_nUncommittedNoteAddress == 0xFFFFFFFF)
        return;

    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes != nullptr)
    {
        const auto* pNoteModel = pMemoryNotes->FindNote(m_nUncommittedNoteAddress);
        const std::wstring pNote = pNoteModel ? pNoteModel->GetNote() : L"";

        if (pNote != m_sOriginalNoteValue)
        {
            m_nUncommittedNoteAddress = 0xFFFFFFFF;

            std::vector<ra::data::models::AssetModelBase*> vAssets;
            vAssets.push_back(pMemoryNotes);
            pGameContext.Assets().SaveAssets(vAssets);

            UpdateNoteButtons();
        }
    }

    m_nUncommittedNoteAddress = 0xFFFFFFFF;
    m_sOriginalNoteValue.clear();
}

void MemoryInspectorViewModel::UpdateNoteButtons()
{
    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes == nullptr || !CanModifyNotes())
    {
        SetValue(IsCurrentAddressNoteReadOnlyProperty, true);
        SetValue(CanEditCurrentAddressNoteProperty, false);
        SetValue(CanPublishCurrentAddressNoteProperty, false);
        SetValue(CanRevertCurrentAddressNoteProperty, false);
    }
    else
    {
        SetValue(CanEditCurrentAddressNoteProperty, true);

        if (m_bNoteIsIndirect)
        {
            SetValue(IsCurrentAddressNoteReadOnlyProperty, true);
            SetValue(CanPublishCurrentAddressNoteProperty, false);
            SetValue(CanRevertCurrentAddressNoteProperty, false);
        }
        else
        {
            const bool bOffline = ra::services::ServiceLocator::Get<ra::services::IConfiguration>()
                .IsFeatureEnabled(ra::services::Feature::Offline);
            const auto nAddress = GetCurrentAddress();
            const auto bModified = pMemoryNotes->IsNoteModified(nAddress);

            SetValue(IsCurrentAddressNoteReadOnlyProperty, false);
            SetValue(CanPublishCurrentAddressNoteProperty, !bOffline && bModified);
            SetValue(CanRevertCurrentAddressNoteProperty, bModified);
        }
    }
}

void MemoryInspectorViewModel::OnMemoryNoteMoved(ra::data::ByteAddress nOldAddress, ra::data::ByteAddress nNewAddress, const std::wstring& sNote)
{
    const auto nCurrentAddress = GetCurrentAddress();
    if (nNewAddress == nCurrentAddress)
        OnMemoryNoteChanged(nCurrentAddress, sNote);
    else if (nOldAddress == nCurrentAddress)
        OnMemoryNoteChanged(nCurrentAddress, L"");
}

void MemoryInspectorViewModel::OnMemoryNoteChanged(ra::data::ByteAddress nAddress, const std::wstring& sNewNote)
{
    if (nAddress == GetCurrentAddress())
    {
        // call the override that asks for an author to see if there's a non-indirect note at
        // the address. if so, use it.
        const auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
        const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();

        const auto* pDirectNote = pMemoryNotes ? pMemoryNotes->FindNote(nAddress, false) : nullptr;
        if (pDirectNote)
        {
            // non indirect note found. normally, this will match sNewNote, but sometimes sNewNote
            // will be for an indirect note sharing the address, so always use the direct note
            m_bNoteIsIndirect = false;
            SetCurrentAddressNoteInternal(pDirectNote->GetNote());
        }
        else
        {
            // no direct note at address
            if (sNewNote.length() == 0)
            {
                // empty note notification is probably a deleted note, but check to be sure
                const auto* pIndirectNote = pMemoryNotes ? pMemoryNotes->FindNote(nAddress, true) : nullptr;
                m_bNoteIsIndirect = (pIndirectNote != nullptr);
            }
            else
            {
                // non-empty note. must be indirect
                m_bNoteIsIndirect = true;
            }

            SetCurrentAddressNoteInternal(sNewNote);
        }

        UpdateNoteButtons();
    }
}

void MemoryInspectorViewModel::SetCurrentAddressNoteInternal(const std::wstring& sValue)
{
    m_bSyncingMemoryNote = true;
    SetValue(CurrentAddressNoteProperty, sValue);
    m_bSyncingMemoryNote = false;
}

void MemoryInspectorViewModel::OnCurrentAddressChanged(ra::data::ByteAddress nNewAddress)
{
    SaveUncommittedNote();

    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();

    std::vector<ra::data::models::MemoryNoteModel::Reference> vChain;
    if (pMemoryNotes)
        pMemoryNotes->GetChainTo(vChain, nNewAddress);

    if (vChain.empty())
    {
        m_bNoteIsIndirect = false;

        SetCurrentAddressNoteInternal(L"");
    }
    else if (vChain.size() == 1 && vChain.front().nAddress == nNewAddress)
    {
        m_bNoteIsIndirect = false;

        SetCurrentAddressNoteInternal(vChain.front().pMemoryNote->GetNote());
    }
    else
    {
        m_bNoteIsIndirect = true;

        std::wstring sIndirectNote;
        const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();

        for (const auto& pChain : vChain)
        {
            const auto pPointerNote = dynamic_cast<const ra::data::models::PointerMemoryNoteModel*>(pChain.pMemoryNote);
            if (pPointerNote)
            {
                sIndirectNote += ra::util::String::Printf(L"[Indirect from %s]\r\n", pMemoryContext.FormatAddress(pChain.nAddress));
                continue;
            }

            const auto pArrayNote = dynamic_cast<const ra::data::models::ArrayMemoryNoteModel*>(pChain.pMemoryNote);
            if (pArrayNote)
            {
                if (pArrayNote->GetElementCount() == 1)
                    sIndirectNote += ra::util::String::Printf(L"[Struct at %s]\r\n", pMemoryContext.FormatAddress(pChain.nAddress));
                else
                    sIndirectNote += ra::util::String::Printf(L"[Array at %s, element %u]\r\n",
                        pMemoryContext.FormatAddress(pChain.nAddress), pChain.nElementIndex);

                continue;
            }
        }

        sIndirectNote += vChain.back().pMemoryNote->GetNote();
        SetCurrentAddressNoteInternal(sIndirectNote);
    }

    UpdateNoteButtons();

    // update selected items in the search results
    if (m_pSearch.HasSelection())
    {
        bool isSelected = false;
        for (auto& pResult : m_pSearch.Results())
        {
            if (pResult.nAddress == nNewAddress)
            {
                isSelected = pResult.IsSelected();
                break;
            }
        }

        if (!isSelected)
            m_pSearch.ClearSelection();
    }

    // update viewer first so memory will be ready for GetValueAtAddress call
    m_pViewer.SetAddress(nNewAddress);

    const auto nValue = Viewer().GetValueAtAddress(nNewAddress);
    SetValue(CurrentAddressValueProperty, nValue);
}

std::string MemoryInspectorViewModel::GetCurrentAddressMemRefChain() const
{
    const auto nAddress = GetCurrentAddress();

    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();

    std::vector<ra::data::models::MemoryNoteModel::Reference> vChain;
    if (pMemoryNotes && pMemoryNotes->GetChainTo(vChain, nAddress))
    {
        auto& pLeafReference = vChain.back();
        const auto* pLeafNote = pLeafReference.pMemoryNote;
        Expects(pLeafNote != nullptr);

        const auto* pArrayLeafNote = dynamic_cast<const ra::data::models::ArrayMemoryNoteModel*>(pLeafNote);
        const auto* pStructuredLeafNote = dynamic_cast<const ra::data::models::StructuredMemoryNoteModel*>(pLeafNote);
        const bool bInsideMultiByteNote = (pStructuredLeafNote == nullptr && pLeafNote->GetBytes() > 1 &&
            pLeafReference.nAddress != nAddress);

        std::unique_ptr<ra::data::models::MemoryNoteModel> pTemporaryNote;
        const auto pCreateVirtualLeafNote = [this, &pLeafReference](ra::data::ByteAddress nVirtualAddress)
        {
            auto pNote = ra::data::models::MemoryNoteModel::Parse(L"Virtual Note");
            pNote->SetAddress(nVirtualAddress);
            // Use the selected viewer mode size as no explicit size could be determined.
            pNote->SetMemSize(Viewer().GetSize());
            pLeafReference.pMemoryNote = pNote.get();
            return pNote;
        };

        if (pArrayLeafNote != nullptr)
        {
            const auto nOffsetWithinElement = nAddress - pLeafReference.nAddress;
            pTemporaryNote = pCreateVirtualLeafNote(pArrayLeafNote->GetAddress()
                + (pLeafReference.nElementIndex * pArrayLeafNote->GetElementSize())
                + nOffsetWithinElement);
        }
        else if (bInsideMultiByteNote)
        {
            pTemporaryNote = pCreateVirtualLeafNote(pLeafNote->GetAddress() + (nAddress - pLeafReference.nAddress));
        }
        else if (pLeafNote->GetMemSize() >= ra::data::Memory::Size::Unknown)
        {
            pTemporaryNote = pCreateVirtualLeafNote(pLeafNote->GetAddress());
        }

        return ra::data::util::AchievementLogicSerializer::BuildMemRefChain(vChain);
    }

    std::string sMemRef;
    ra::data::util::AchievementLogicSerializer::AppendConditionType(
        sMemRef, ra::data::Requirement::Type::Measured);
    ra::data::util::AchievementLogicSerializer::AppendOperand(
        sMemRef, ra::data::Requirement::OperandType::Address, Viewer().GetSize(), nAddress);
    return sMemRef;
}

void MemoryInspectorViewModel::BookmarkCurrentAddress() const
{
    auto& pBookmarks = ra::services::ServiceLocator::GetMutable<ra::ui::viewmodels::WindowManager>().MemoryBookmarks;
    if (!pBookmarks.IsVisible())
        pBookmarks.Show();

    pBookmarks.AddBookmark(GetCurrentAddressMemRefChain());
}

void MemoryInspectorViewModel::PublishCurrentAddressNote()
{
    if (!CanPublishCurrentAddressNote())
        return;

    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes == nullptr)
        return;

    // disable buttons while publishing
    SetValue(CanPublishCurrentAddressNoteProperty, false);

    const auto nAddress = GetCurrentAddress();

    ra::ui::viewmodels::AssetUploadViewModel vmAssetUpload;
    vmAssetUpload.QueueMemoryNote(*pMemoryNotes, nAddress);
    vmAssetUpload.ShowModal(*this);

    if (vmAssetUpload.HasFailures())
        vmAssetUpload.ShowResults();

    if (pMemoryNotes->IsNoteModified(nAddress))
    {
        // if canceled, re-enable buttons
        SetValue(CanPublishCurrentAddressNoteProperty, true);
    }
    else
    {
        // if we flagged the text as modified to be written on address change, do so now
        SaveUncommittedNote();

        UpdateNoteButtons();
    }
}

void MemoryInspectorViewModel::RevertCurrentAddressNote()
{
    if (!CanRevertCurrentAddressNote())
        return;

    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes == nullptr)
        return;

    const auto nAddress = GetCurrentAddress();
    const auto* pOriginalNote = pMemoryNotes->GetServerNote(nAddress);
    if (pOriginalNote != nullptr)
    {
        ra::ui::viewmodels::MessageBoxViewModel vmPrompt;
        const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();
        vmPrompt.SetHeader(ra::util::String::Printf(L"Revert note for address %s?", pMemoryContext.FormatAddress(nAddress)));
        vmPrompt.SetMessage(L"This will discard all local work and revert the note to the last state retrieved from the server.");
        vmPrompt.SetButtons(ra::ui::viewmodels::MessageBoxViewModel::Buttons::YesNo);
        if (vmPrompt.ShowModal() == DialogResult::No)
            return;

        // make a copy as the original note will be destroyed when we eliminate the modification
        const std::wstring pOriginalNoteCopy = *pOriginalNote;
        pMemoryNotes->SetNote(nAddress, pOriginalNoteCopy);

        SaveUncommittedNote();
        UpdateNoteButtons();
    }
}

void MemoryInspectorViewModel::OpenNotesList()
{
    auto& pWindowManager = ra::services::ServiceLocator::GetMutable<ra::ui::viewmodels::WindowManager>();
    pWindowManager.MemoryNotes.Show();
}

bool MemoryInspectorViewModel::NextNote()
{
    const auto nCurrentAddress = GetCurrentAddress();
    ra::data::ByteAddress nNewAddress = nCurrentAddress;
    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes != nullptr)
    {
        nNewAddress = pMemoryNotes->GetNextNoteAddress(nCurrentAddress, true);
        if (nNewAddress == 0xFFFFFFFF)
            nNewAddress = nCurrentAddress;
    }

    if (nNewAddress != nCurrentAddress)
    {
        SetCurrentAddress(nNewAddress);
        return true;
    }

    return false;
}

bool MemoryInspectorViewModel::PreviousNote()
{
    const auto nCurrentAddress = GetCurrentAddress();
    ra::data::ByteAddress nNewAddress = nCurrentAddress;
    auto& pGameContext = ra::services::ServiceLocator::GetMutable<ra::data::context::GameContext>();
    const auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    if (pMemoryNotes != nullptr)
    {
        nNewAddress = pMemoryNotes->GetPreviousNoteAddress(nCurrentAddress, true);
        if (nNewAddress == 0xFFFFFFFF)
            nNewAddress = nCurrentAddress;
    }

    if (nNewAddress != nCurrentAddress)
    {
        SetCurrentAddress(nNewAddress);
        return true;
    }

    return false;
}

void MemoryInspectorViewModel::ToggleBit(int nBit)
{
    const auto nAddress = GetCurrentAddress();
    auto nValue = GetValue(CurrentAddressValueProperty);
    nValue ^= (1 << nBit);

    // push the updated value to the emulator
    const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();
    pMemoryContext.WriteMemoryByte(nAddress, gsl::narrow_cast<uint8_t>(nValue));

    // update the local value, which will cause the bits string to get updated
    SetValue(CurrentAddressValueProperty, nValue);
}

void MemoryInspectorViewModel::OnBeforeActiveGameChanged()
{
    SaveUncommittedNote();
}

void MemoryInspectorViewModel::OnActiveGameChanged()
{
    m_nUncommittedNoteAddress = 0xFFFFFFFF;
    m_sOriginalNoteValue.clear();

    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    if (pGameContext.GameId() == 0)
    {
        SetWindowTitle(L"Memory Inspector [no game loaded]");
        SetValue(CanModifyNotesProperty, false);
    }
    else
    {
        if (pGameContext.GetMode() == ra::data::context::GameContext::Mode::CompatibilityTest)
            SetWindowTitle(L"Memory Inspector [compatibility mode]");
        else
            SetWindowTitle(L"Memory Inspector");

        SetValue(CanModifyNotesProperty, true);
    }

    UpdateNoteButtons();

    if (pGameContext.GameId() != m_nGameId)
    {
        m_nGameId = pGameContext.GameId();
        Search().ClearResults();
    }
}

void MemoryInspectorViewModel::OnEndGameLoad()
{
    const auto& pGameContext = ra::services::ServiceLocator::Get<ra::data::context::GameContext>();
    auto* pMemoryNotes = pGameContext.Assets().FindMemoryNotes();
    const auto nFirstAddress = (pMemoryNotes != nullptr) ? pMemoryNotes->FirstNoteAddress() : 0U;
    SetCurrentAddress(nFirstAddress);
}

} // namespace viewmodels
} // namespace ui
} // namespace ra
