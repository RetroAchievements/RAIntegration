#ifndef RA_CONTEXT_IRCCLIENT_H
#define RA_CONTEXT_IRCCLIENT_H
#pragma once

#include <rcheevos/include/rc_client.h>

#include <functional>
#include <memory>
#include <string>

namespace ra {
namespace context {

class IRcClient
{
public:
    virtual ~IRcClient() noexcept;
    IRcClient(const IRcClient&) noexcept = delete;
    IRcClient& operator=(const IRcClient&) noexcept = delete;
    IRcClient(IRcClient&&) noexcept = delete;
    IRcClient& operator=(IRcClient&&) noexcept = delete;

    /// <summary>
    /// Shuts down the runtime.
    /// </summary>
    virtual void Shutdown() noexcept {};

    /// <summary>
    /// Gets the underlying rc_client object for directly calling into rcheevos.
    /// </summary>
    rc_client_t* GetClient() const noexcept { return m_pClient.get(); }

    /// <summary>
    /// Sets the username and api_token fields of an API request.
    /// </summary>
    virtual void AddAuthentication(const char** username, const char** api_token) const = 0;

    /// <summary>
    /// Gets the underlying rc_client object for directly calling into rcheevos.
    /// </summary>
    rc_api_host_t* GetHost() const noexcept;

    /// <summary>
    /// Makes an API call to the server asynchronously.
    /// </summary>
    /// <param name="pRequest">Information about the API call to make.</param>
    /// <param name="fCallback">Function to call with the API response.</param>
    /// <param name="pCallbackData">Additional data to pass to the <paramref name="fCallback" /> function.</param>
    virtual void DispatchRequest(const rc_api_request_t& pRequest, std::function<void(const rc_api_server_response_t&, void*)> fCallback, void* fCallbackData) const = 0;

    /// <summary>
    /// Makes an API call to the server synchronously.
    /// </summary>
    /// <param name="pRequest">Information about the API call to make.</param>
    /// <param name="pResponse">[out] The response from the server.</param>
    /// <param name="sResponseBuffer">A buffer to hold the raw response content from the server.</param>
    virtual void SendRequest(const rc_api_request_t& pRequest, rc_api_server_response_t& pResponse, std::string& sResponseBuffer) const = 0;

    /// <summary>
    /// Sleep for a short time to prevent the server from throttling us.
    /// </summary>
    virtual void Rest() const noexcept(false) {}

    /// <summary>
    /// Extracts an error message from a response.
    /// </summary>
    static const std::wstring GetErrorMessage(int nResult, const rc_api_response_t& pResponse);

    /// <summary>
    /// Gets whether or not hardcore is enabled.
    /// </summary>
    bool IsHardcodeEnabled() const noexcept
    {
        return rc_client_get_hardcore_enabled(GetClient());
    }

protected:
    IRcClient() noexcept = default;

    std::unique_ptr<rc_client_t> m_pClient;
};

} // namespace context
} // namespace ra

#endif RA_CONTEXT_IRCCLIENT_H
