#ifndef RA_UI_STRUCTUREDDATABROWSERVIEWMODEL_H
#define RA_UI_STRUCTUREDDATABROWSERVIEWMODEL_H
#pragma once

#include "data\context\EmulatorContext.hh"
#include "data\context\GameContext.hh"

#include "util\StringBuilder.hh"

#include "ui\WindowViewModelBase.hh"
#include "ui\viewmodels\MemoryWatchListViewModel.hh"

namespace ra {
namespace data {
namespace models {

class MemoryNoteModel;
class StructuredMemoryNoteModel;

} // namespace models
} // namespace data
} // namespace ra

namespace ra {
namespace ui {
namespace viewmodels {

class StructuredDataBrowserViewModel : public WindowViewModelBase,
    protected ra::data::context::GameContext::NotifyTarget,
    protected ra::data::context::EmulatorContext::DispatchesReadMemory,
    protected ra::ui::ViewModelBase::NotifyTarget,
    protected ra::ui::ViewModelCollectionBase::NotifyTarget
{
public:
    GSL_SUPPRESS_F6 StructuredDataBrowserViewModel();
    ~StructuredDataBrowserViewModel() noexcept = default;

    StructuredDataBrowserViewModel(const StructuredDataBrowserViewModel&) noexcept = delete;
    StructuredDataBrowserViewModel& operator=(const StructuredDataBrowserViewModel&) noexcept = delete;
    StructuredDataBrowserViewModel(StructuredDataBrowserViewModel&&) noexcept = delete;
    StructuredDataBrowserViewModel& operator=(StructuredDataBrowserViewModel&&) noexcept = delete;

    void InitializeNotifyTargets();

    /// <summary>
    /// Gets the list of available root addresses.
    /// </summary>
    LookupItemViewModelCollection& RootAddresses() noexcept { return m_vRootAddresses; }

    /// <summary>
    /// Gets the list of available root addresses.
    /// </summary>
    const LookupItemViewModelCollection& RootAddresses() const noexcept { return m_vRootAddresses; }

    /// <summary>
    /// The <see cref="ModelProperty" /> for the selected root address.
    /// </summary>
    static const IntModelProperty SelectedRootAddressProperty;

    /// <summary>
    /// Gets the selected root address.
    /// </summary>
    ra::data::ByteAddress GetSelectedRootAddress() const { return GetValue(SelectedRootAddressProperty); }

    /// <summary>
    /// Sets the selected root address.
    /// </summary>
    void SetSelectedRootAddress(const ra::data::ByteAddress nValue) { SetValue(SelectedRootAddressProperty, nValue); }
    
    /// <summary>
    /// The <see cref="ModelProperty" /> for whether or not a root address is selected.
    /// </summary>
    static const BoolModelProperty HasSelectedRootAddressProperty;

    /// <summary>
    /// Gets whether or not a root address is selected.
    /// </summary>
    bool HasSelectedRootAddress() const { return GetValue(HasSelectedRootAddressProperty); }


    class StructFieldViewModel : public MemoryWatchViewModel
    {
    public:
        /// <summary>
        /// The <see cref="ModelProperty" /> for the field offset.
        /// </summary>
        static const StringModelProperty OffsetProperty;

        /// <summary>
        /// Gets the field offset.
        /// </summary>
        const std::wstring& GetOffset() const { return GetValue(OffsetProperty); }

        /// <summary>
        /// Sets the field offset.
        /// </summary>
        void SetOffset(const std::wstring& sValue) { SetValue(OffsetProperty, sValue); }

        void FormatOffset();

        /// <summary>
        /// The <see cref="ModelProperty" /> for the field note body.
        /// </summary>
        static const StringModelProperty BodyProperty;

        /// <summary>
        /// Gets the field note body.
        /// </summary>
        const std::wstring& GetBody() const { return GetValue(BodyProperty); }

        /// <summary>
        /// Sets the field note body.
        /// </summary>
        void SetBody(const std::wstring& sValue) { SetValue(BodyProperty, sValue); }

        using MemoryWatchViewModel::SetAddressWithoutUpdatingValue;

        int32_t m_nOffset = 0; // offset to field from parent
        int32_t m_nIndent = 0; // depth of field
        uint32_t m_nIndex = 0; // index for array fields
        const ra::data::models::MemoryNoteModel* m_pNote = nullptr;
        bool m_bFormattingOffset = false;
    };

    /// <summary>
    /// The <see cref="ModelProperty" /> for the current field's note.
    /// </summary>
    static const StringModelProperty CurrentFieldNoteProperty;

    /// <summary>
    /// Gets the current field's note.
    /// </summary>
    const std::wstring& GetCurrentFieldNote() const { return GetValue(CurrentFieldNoteProperty); }

    /// <summary>
    /// Sets the current field's note.
    /// </summary>
    void SetCurrentFieldNote(const std::wstring& sValue) { SetValue(CurrentFieldNoteProperty, sValue); }

    class StructureNodeViewModel : public LookupItemViewModel
    {
    public:
        static const int RootNodeId = -1;

        StructureNodeViewModel(gsl::index nParentIndex, int32_t nOffset, uint32_t nIndex, const std::wstring& sLabel) noexcept
            : LookupItemViewModel(nParentIndex < 0 ? RootNodeId : gsl::narrow_cast<int>((nParentIndex << 24) | (nOffset & 0x00FFFFFF)), sLabel),
              m_nParentIndex(nParentIndex),
              m_nOffset(nOffset),
              m_nIndex(nIndex)
        {
        }

        bool IsRootNode() const noexcept { return m_nParentIndex == -1; }
        gsl::index GetParentIndex() const noexcept { return m_nParentIndex; }
        int32_t GetOffset() const noexcept { return m_nOffset; }
        uint32_t GetIndex() const noexcept { return m_nIndex; }

    private:
        gsl::index m_nParentIndex = -1;
        int32_t m_nOffset = 0;
        uint32_t m_nIndex = 0;
    };

    /// <summary>
    /// Gets the list of available nodes associated to the selected root address.
    /// </summary>
    LookupItemViewModelCollection& Nodes() noexcept { return m_vNodes; }

    /// <summary>
    /// Gets the list of available nodes associated to the selected root address.
    /// </summary>
    const LookupItemViewModelCollection& Nodes() const noexcept { return m_vNodes; }

    /// <summary>
    /// The <see cref="ModelProperty" /> for the selected node.
    /// </summary>
    static const IntModelProperty SelectedNodeProperty;

    /// <summary>
    /// Gets the selected node index.
    /// </summary>
    int GetSelectedNode() const { return GetValue(SelectedNodeProperty); }

    /// <summary>
    /// Sets the selected node index.
    /// </summary>
    void SetSelectedNode(int nValue) { SetValue(SelectedNodeProperty, nValue); }

    /// <summary>
    /// The <see cref="ModelProperty" /> for whether or not a node is selected.
    /// </summary>
    static const BoolModelProperty HasSelectedNodeProperty;

    /// <summary>
    /// Gets whether or not a node is selected.
    /// </summary>
    bool HasSelectedNode() const { return GetValue(HasSelectedNodeProperty); }

    /// <summary>
    /// The <see cref="ModelProperty" /> for the selected node's note text.
    /// </summary>
    static const StringModelProperty SelectedNodeNoteProperty;

    /// <summary>
    /// Gets the selected node's note text.
    /// </summary>
    const std::wstring& GetSelectedNodeNote() const { return GetValue(SelectedNodeNoteProperty); }

    /// <summary>
    /// Sets the selected node's note text.
    /// </summary>
    void SetSelectedNodeNote(const std::wstring& sValue) { SetValue(SelectedNodeNoteProperty, sValue); }

    /// <summary>
    /// Gets the address chain list from the selected root address to the selected node.
    /// </summary>
    ViewModelCollection<StructFieldViewModel>& AddressChain() noexcept { return m_vAddressChain; }

    /// <summary>
    /// Gets the address chain list from the selected root address to the selected node.
    /// </summary>
    const ViewModelCollection<StructFieldViewModel>& AddressChain() const noexcept { return m_vAddressChain; }

    /// <summary>
    /// Gets the list of fields for the selected note.
    /// </summary>
    MemoryWatchListViewModel& Fields() noexcept { return m_vmFields; }

    /// <summary>
    /// Gets the list of fields for the selected note..
    /// </summary>
    const MemoryWatchListViewModel& Fields() const noexcept { return m_vmFields; }

    void NewField();
    void RemoveSelectedField();

    void DoFrame();

    void CopyDefinition() const;
    void BookmarkCurrentField() const;

protected:
    void OnValueChanged(const BoolModelProperty::ChangeArgs& args) override;
    void OnValueChanged(const IntModelProperty::ChangeArgs& args) override;
    void OnValueChanged(const StringModelProperty::ChangeArgs& args) override;

    // ViewModelCollectionBase::NotifyTarget
    void OnViewModelStringValueChanged(gsl::index nIndex, const StringModelProperty::ChangeArgs& args) override;
    void OnViewModelIntValueChanged(gsl::index nIndex, const IntModelProperty::ChangeArgs& args) override;

    // GameContext::NotifyTarget
    void OnActiveGameChanged() override;
    void OnEndGameLoad() override;
    void OnMemoryNoteChanged(ra::data::ByteAddress nAddress, const std::wstring& sNewNote) override;

    // ViewModelBase::NotifyTarget
    void OnViewModelIntValueChanged(const IntModelProperty::ChangeArgs& args) override;

private:
    void OnCurrentAddressChanged(ra::data::ByteAddress nNewAddress);
    void OnSelectedNodeChanged(int nNode);
    void OnSelectedFieldChanged(int nNode);
    void OnFieldSizeChanged(gsl::index nIndex);
    void OnFieldOffsetChanged(gsl::index nIndex, const std::wstring& sNewOffset);
    void LoadNote(const ra::data::models::MemoryNoteModel* pNote, uint32_t nElementIndex);
    void LoadNodes(const ra::data::models::MemoryNoteModel* pNote);
    const ra::data::models::MemoryNoteModel* FindNestedMemoryNoteModel(const ra::data::models::MemoryNoteModel& pRootNote, int nNewNode);
    void GetAddressChain(gsl::index nIndex, std::stack<const StructureNodeViewModel*>& sChain) const;
    void SyncField(StructFieldViewModel& pFieldViewModel, const ra::data::models::MemoryNoteModel& pOffsetNote);
    void UpdateAddressVisibility(ra::data::ByteAddress nAddress, const ra::data::models::MemoryNoteModel* pNote);
    const ra::data::models::MemoryNoteModel::Reference UpdateAddressChain(int nNewNode);
    void UpdateAddressChainRowColor(StructFieldViewModel& pRow);
    void UpdateAddressChainValues();
    void UpdateValues();
    const StructFieldViewModel* GetSelectedAddressChainRow() const;
    bool HasArrayAncestor(const ra::data::models::MemoryNoteModel& pNote) const noexcept;
    ra::data::ByteAddress GetNoteBaseAddress(const ra::data::models::StructuredMemoryNoteModel& pStructuredNote) const;
    ra::data::ByteAddress GetCurrentNoteBaseAddress() const;
    std::string GetMemRefChain(bool bMeasured) const;
    uint32_t FindArrayElementIndex(const ra::data::models::MemoryNoteModel& pArrayNote) const noexcept;

    void UpdateSourceMemoryNote();
    void BuildNote(ra::util::StringBuilder& builder,
                   std::stack<const StructuredDataBrowserViewModel::StructureNodeViewModel*>& sChain,
                   const ra::data::models::MemoryNoteModel& pNote, std::wstring& sIndent);
    void BuildNoteForCurrentNode(ra::util::StringBuilder& builder,
                                 std::stack<const StructuredDataBrowserViewModel::StructureNodeViewModel*>& sChain,
                                 std::wstring& sIndent);

    LookupItemViewModelCollection m_vRootAddresses;
    LookupItemViewModelCollection m_vNodes;
    ViewModelCollection<StructFieldViewModel> m_vAddressChain;
    MemoryWatchListViewModel m_vmFields;
    bool m_bSyncingAddress = false;
    bool m_bSyncingNote = false;
    bool m_bRebuildNodes = false;

    std::mutex m_mtxLoadNote;

    const ra::data::models::MemoryNoteModel* m_pCurrentNote = nullptr;
};

} // namespace viewmodels
} // namespace ui
} // namespace ra

#endif !RA_UI_STRUCTUREDDATABROWSERVIEWMODEL_H
