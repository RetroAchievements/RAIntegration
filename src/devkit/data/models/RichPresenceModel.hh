#ifndef RA_DATA_MODELS_RICHPRESENCE_MODEL_H
#define RA_DATA_MODELS_RICHPRESENCE_MODEL_H
#pragma once

#include "data/models/AssetModelBase.hh"

struct rc_client_game_info_t;
struct rc_richpresence_t;
struct rc_runtime_richpresence_t;

namespace ra {
namespace data {
namespace models {

class RichPresenceModel : public AssetModelBase
{
public:
    RichPresenceModel() noexcept;

    /// <summary>
    /// The <see cref="ModelProperty" /> for the rich presence script.
    /// </summary>
    static const IntModelProperty ScriptProperty;

    /// <summary>
    /// Gets the rich presence script.
    /// </summary>
    const std::string& GetScript() const { return GetAssetDefinition(m_pScript); }

    /// <summary>
    /// Sets the rich presence script.
    /// </summary>
    void SetScript(const std::string& sScript);

    /// <summary>
    /// Gets the current evaluation of the rich presence script.
    /// </summary>
    std::wstring GetDisplayMessage() const;

    /// <summary>
    /// Initializes from a published script.
    /// </summary>
    /// <param name="pDefinition">Pre-parsed script already loaded in the runtime.</param>
    /// <param name="sScript">Unparsed script. Ignored unless <paramref name="pDefinition"/> is <c>nullptr</c>.</param>
    void InitializeFromPublishedScript(const rc_runtime_richpresence_t* pDefinition, const std::string& sScript);

    /// <summary>
    /// Revert to file state (if available) or server state if not.
    /// </summary>
    void ReloadRichPresenceScript();

    void Activate() override;
    void Deactivate() override;

    void Serialize(ra::services::TextWriter& pWriter) const noexcept override;
    bool Deserialize(ra::util::Tokenizer& pTokenizer) noexcept override;

    const struct rc_richpresence_t* GetRuntimeDefinition() const;
    struct rc_richpresence_t* GetMutableRuntimeDefinition();

    const struct rc_runtime_richpresence_t* GetPublishedRuntimeDefinition() const noexcept { return m_pPublishedRichPresenceInfo; }

    /// <summary>
    /// Gets the maximum size of the rich presence script.
    /// </summary>
    /// <remarks>
    /// This is the absolute maximum number of bytes (in UTF-8).
    /// There's a soft limit of 60000 characters due to the way the webpage validates length.
    /// </remarks>
    static constexpr size_t MaxScriptLength = 65535;

protected:
    void OnValueChanged(const IntModelProperty::ChangeArgs& args) override;

    bool ValidateAsset(std::wstring& sErrorMessage) override;

private:
    void WriteRichPresenceScript();

    void DetachRuntimeRichPresence(struct rc_client_game_info_t* pGame) noexcept;
    void SyncScriptToRuntime();
    void ParseScript();
    AssetDefinition m_pScript;

    // the current achievement information
    struct rc_runtime_richpresence_t* m_pRichPresenceInfo = nullptr;

    // the original achievement information received from the server
    const struct rc_runtime_richpresence_t* m_pPublishedRichPresenceInfo = nullptr;

    std::unique_ptr<uint8_t[]> m_pDefinitionBuffer;
    std::wstring m_sParseError;
};

} // namespace models
} // namespace data
} // namespace ra

#endif RA_DATA_RICHPRESENCE_MODEL_H
