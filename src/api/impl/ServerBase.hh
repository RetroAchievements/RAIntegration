#ifndef SERVERBASE_HH
#define SERVERBASE_HH
#pragma once

#include "api/IServer.hh"

#include "util\Strings.hh"

#include <string>

namespace ra {
namespace api {
namespace impl {

class ServerBase : public IServer
{
public:
    // === other functions ===

    UploadBadge::Response UploadBadge(const UploadBadge::Request&) override
    {
        return UnsupportedApi<UploadBadge::Response>(UploadBadge::Name());
    }

protected:
    template<typename TResponse>
    inline typename TResponse UnsupportedApi(const char* const _RESTRICT apiName) const
    {
        static_assert(std::is_base_of<ApiResponseBase, TResponse>::value, "TResponse must derive from ApiResponseBase");

        TResponse response;
        response.Result = ApiResult::Unsupported;
        response.ErrorMessage = ra::util::String::Printf("%s is not supported by %s.", apiName, Name());
        return response;
    }
};

} // namespace impl
} // namespace api
} // namespace ra

#endif /* !SERVERBASE_HH */
