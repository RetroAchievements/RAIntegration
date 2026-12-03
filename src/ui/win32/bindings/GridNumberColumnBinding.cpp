#include "GridNumberColumnBinding.hh"

#include "GridBinding.hh"

#include "RA_Defs.h"

#include "ui\viewmodels\MessageBoxViewModel.hh"

namespace ra {
namespace ui {
namespace win32 {
namespace bindings {

bool GridNumberColumnBinding::SetText(ra::ui::ViewModelCollectionBase& vmItems, gsl::index nIndex, const std::wstring& sValue)
{
    std::wstring sError;
    unsigned int nValue = 0U;

    if (!ra::util::String::TryParseUInt32(sValue, nValue, &sError))
    {
        ra::ui::viewmodels::MessageBoxViewModel::ShowWarningMessage(L"Invalid Input", sError);
        return false;
    }
    else if (nValue > m_nMaximum)
    {
        ra::ui::viewmodels::MessageBoxViewModel::ShowWarningMessage(L"Invalid Input", ra::util::String::Printf(L"Value cannot exceed %lu", m_nMaximum));
        return false;
    }

    vmItems.SetItemValue(nIndex, *m_pBoundProperty, ra::to_signed(nValue));
    return true;
}

} // namespace bindings
} // namespace win32
} // namespace ui
} // namespace ra
