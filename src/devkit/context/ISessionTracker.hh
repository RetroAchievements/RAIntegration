#ifndef RA_CONTEXT_ISESSIONTRACKER_HH
#define RA_CONTEXT_ISESSIONTRACKER_HH
#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace ra {
namespace context {

class ISessionTracker
{
public:
    ISessionTracker() noexcept = default;
    virtual ~ISessionTracker() noexcept = default;
    ISessionTracker(const ISessionTracker&) noexcept = delete;
    ISessionTracker& operator=(const ISessionTracker&) noexcept = delete;
    ISessionTracker(ISessionTracker&&) noexcept = delete;
    ISessionTracker& operator=(ISessionTracker&&) noexcept = delete;
    
    /// <summary>
    /// Initializes the session data for the specified user.
    /// </summary>
    virtual void Initialize(const std::string& sUsername) = 0;

    /// <summary>
    /// Begins a new session for the specified game.
    /// </summary>
    virtual void BeginSession(uint32_t nGameId) = 0;
    
    /// <summary>
    /// Ends the current session.
    /// </summary>
    virtual void EndSession() = 0;
    
    /// <summary>
    /// Determines whether any previous session data exists.
    /// </summary>
    virtual bool HasSessionData() const noexcept = 0;

    struct GameStats
    {
        /// <summary>
        /// The game associated to the stats.
        /// </summary>
        uint32_t GameId = 0;

        /// <summary>
        /// How long the user has spent playing the game.
        /// </summary>
        std::chrono::seconds TotalPlayTime{};

        /// <summary>
        /// When the user last started playing the game.
        /// </summary>
        std::chrono::system_clock::time_point LastSessionStart{};
    };

    /// <summary>
    /// Gets information about the <paramref name="nCount" /> most recent sessions.
    /// </summary>
    virtual void GetRecentSessionData(std::vector<GameStats>& vData, size_t nCount) const = 0;

    /// <summary>
    /// Gets the total captured playtime for the specified game.
    /// </summary>
    virtual std::chrono::seconds GetTotalPlaytime(unsigned int nGameId) const = 0;
};

} // namespace context
} // namespace ra

#endif // !RA_CONTEXT_ISESSIONTRACKER_HH
