#ifndef RA_UI_MOCK_EDITOR_THEME_HH
#define RA_UI_MOCK_EDITOR_THEME_HH
#pragma once

#include "services\ServiceLocator.hh"

#include "ui\EditorTheme.hh"

namespace ra {
namespace ui {
namespace mocks {

class MockEditorTheme : public EditorTheme
{
public:
    MockEditorTheme() noexcept : m_Override(this)
    {
    }

private:
    ra::services::ServiceLocator::ServiceOverride<ra::ui::EditorTheme> m_Override;

    mutable std::vector<std::wstring> m_vAudioFilesPlayed;
};

} // namespace mocks
} // namespace ui
} // namespace ra

#endif // !RA_UI_MOCK_EDITOR_THEME_HH
