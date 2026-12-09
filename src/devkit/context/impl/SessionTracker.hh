#ifndef RA_CONTEXT_IMPL_SESSIONTRACKER_HH
#define RA_CONTEXT_IMPL_SESSIONTRACKER_HH
#pragma once

#include "context/ISessionTracker.hh"

#include <string>
#include <vector>

namespace ra {
namespace context {
namespace impl {

class SessionTracker : public ISessionTracker
{
public:    
    /// <summary>
    /// Initializes the session data for the specified user.
    /// </summary>
    void Initialize(const std::string& sUsername) override;

    /// <summary>
    /// Begins a new session for the specified game.
    /// </summary>
    void BeginSession(unsigned int nGameId) override;
    
    /// <summary>
    /// Ends the current session.
    /// </summary>
    void EndSession() override;
    
    /// <summary>
    /// Gets the total captured playtime for the specified game.
    /// </summary>
    std::chrono::seconds GetTotalPlaytime(unsigned int nGameId) const override;
    
    /// <summary>
    /// Determines whether any previous session data exists.
    /// </summary>
    bool HasSessionData() const noexcept override { return !m_vGameStats.empty(); }

    /// <summary>
    /// Gets information about the <paramref name="nCount" /> most recent sessions.
    /// </summary>
    void GetRecentSessionData(std::vector<GameStats>& vData, size_t nCount) const override
    {
        nCount = std::min(nCount, m_vGameStats.size());
        vData.assign(m_vGameStats.begin(), m_vGameStats.begin() + nCount);
    }

protected:
    void AddSession(unsigned int nGameId, time_t tSessionStart, std::chrono::seconds tSessionDuration);

    std::wstring m_sUsername;
    uint32_t m_nCurrentGameId = 0;

private:
    void LoadSessions();
    void SortSessions();
    
    void UpdateSession(time_t tSessionStart);
    std::streampos WriteSessionStats(std::chrono::seconds tSessionDuration) const;

    std::chrono::steady_clock::time_point m_tpSessionStart{};
    time_t m_tSessionStart{};

    std::vector<GameStats> m_vGameStats;

    std::streamoff m_nFileWritePosition{};
};

} // namespace util
} // namespace context
} // namespace ra

#endif // !RA_CONTEXT_IMPL_SESSIONTRACKER_HH
