#ifndef RA_UI_WIN32_GRIDMEMORYWATCHVALUECOLUMNBINDING_H
#define RA_UI_WIN32_GRIDMEMORYWATCHVALUECOLUMNBINDING_H
#pragma once

#include "GridBinding.hh"
#include "GridTextColumnBinding.hh"

#include "ui\viewmodels\MemoryWatchViewModel.hh"
#include "ui\viewmodels\MessageBoxViewModel.hh"

#include "util\Strings.hh"

namespace ra {
namespace ui {
namespace win32 {
namespace bindings {

class GridMemoryWatchValueColumnBinding : public ra::ui::win32::bindings::GridTextColumnBinding
{
public:
    GridMemoryWatchValueColumnBinding(const StringModelProperty& pBoundProperty) noexcept :
        ra::ui::win32::bindings::GridTextColumnBinding(pBoundProperty)
    {}

    HWND CreateInPlaceEditor(HWND hParent, InPlaceEditorInfo& pInfo) override
    {
        const auto& vmItems = static_cast<ra::ui::win32::bindings::GridBinding*>(pInfo.pGridBinding)->GetItems();
        if (vmItems.GetItemValue(pInfo.nItemIndex, ra::ui::viewmodels::MemoryWatchViewModel::ReadOnlyProperty))
            return nullptr;

        m_bOpeningIPE = true; // Prevent truncation when editing
        const auto hWnd = ra::ui::win32::bindings::GridTextColumnBinding::CreateInPlaceEditor(hParent, pInfo);
        m_bOpeningIPE = false;
        return hWnd;
    }

    std::wstring GetText(const ra::ui::ViewModelCollectionBase& vmItems, gsl::index nIndex) const override
    {
        std::wstring sText = GridTextColumnBinding::GetText(vmItems, nIndex);

        if (!m_bOpeningIPE && GetWidthType() == WidthType::Pixels)
        {
            // If the text is too wide and it's a float, try to compact the string.
            const size_t nMaxChars = gsl::narrow_cast<size_t>(GetWidth()) / 9;
            if (sText.length() > nMaxChars)
            {
                const auto* vmItem = dynamic_cast<const ra::ui::viewmodels::MemoryWatchViewModel*>(vmItems.GetViewModelAt(nIndex));
                if (vmItem != nullptr && ra::data::Memory::SizeIsFloat(vmItem->GetSize()))
                    ra::util::String::CompactFloat(sText, nMaxChars);
            }
        }

        return sText;
    }

    bool SetText(ra::ui::ViewModelCollectionBase& vmItems, gsl::index nIndex, const std::wstring& sValue) override
    {
        auto* vmItem = dynamic_cast<ra::ui::viewmodels::MemoryWatchViewModel*>(vmItems.GetViewModelAt(nIndex));
        if (vmItem != nullptr)
        {
            std::wstring sError;
            if (!vmItem->SetCurrentValue(sValue, sError))
            {
                ra::ui::viewmodels::MessageBoxViewModel::ShowWarningMessage(L"Invalid Input", sError);
                return false;
            }
        }

        return true;
    }

private:
    bool m_bOpeningIPE = false;
};

} // namespace bindings
} // namespace win32
} // namespace ui
} // namespace ra

#endif // !RA_UI_WIN32_GRIDMEMORYWATCHVALUECOLUMNBINDING_H
