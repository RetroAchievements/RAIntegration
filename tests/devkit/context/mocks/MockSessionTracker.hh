#ifndef RA_CONTEXT_MOCKS_SESSIONTRACKER_HH
#define RA_CONTEXT_MOCKS_SESSIONTRACKER_HH
#pragma once

#include "context/impl/SessionTracker.hh"

#include "services/ServiceLocator.hh"

#include "util/Strings.hh"

namespace ra {
namespace context {
namespace mocks {

class MockSessionTracker : public impl::SessionTracker
{
public:
    MockSessionTracker() noexcept
        : m_Override(this)
    {
    }

    /// <summary>
    /// Initializes the session data for the specified user.
    /// </summary>
    void Initialize(const std::string& sUsername) override
    {
        m_sUsername = ra::util::String::Widen(sUsername);
    }

    const std::wstring& GetUsername() const noexcept { return m_sUsername; }

    void MockSession(uint32_t nGameId, time_t tSessionStart, std::chrono::seconds tSessionDuration)
    {
        impl::SessionTracker::AddSession(nGameId, tSessionStart, tSessionDuration);
    }

    void BeginSession(unsigned int nGameId) noexcept override
    {
        m_nCurrentGameId = nGameId;
    }

    void EndSession() noexcept override
    {
        m_nCurrentGameId = 0;
    }

    uint32_t CurrentSessionGameId() const noexcept { return m_nCurrentGameId; }

private:
    ra::services::ServiceLocator::ServiceOverride<ra::context::ISessionTracker> m_Override;
};

} // namespace mocks
} // namespace context
} // namespace ra

#endif // !RA_SERVICES_MOCK_SESSION_TRACKER_HH
