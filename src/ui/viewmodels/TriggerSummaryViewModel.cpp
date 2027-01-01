#include "TriggerSummaryViewModel.hh"

#include "context\IEmulatorMemoryContext.hh"

#include "data\Memory.hh"
#include "data\context\GameContext.hh"
#include "data\models\ValueMemoryNoteModel.hh"
#include "data\util\IndirectNoteResolver.hh"

#include "services\ServiceLocator.hh"

#include "ui\EditorTheme.hh"

#include "util\Strings.hh"

#include <rcheevos/src/runtime/rc_condition.h>
#include <rcheevos/src/runtime/rc_condset.h>
#include <rcheevos/src/runtime/rc_memref.h>
#include <rcheevos/src/runtime/rc_modified_memref.h>
#include <rcheevos/src/runtime/rc_operand.h>

namespace ra {
namespace ui {
namespace viewmodels {

const StringModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::IndicesProperty("TriggerClauseViewModel", "Indices", L"");
const StringModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::ReferenceProperty("TriggerClauseViewModel", "Reference", L"0x0000");
const StringModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::OperationProperty("TriggerClauseViewModel", "Operation", L"is");
const StringModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::TargetProperty("TriggerClauseViewModel", "Target", L"");
const StringModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::TallyProperty("TriggerClauseViewModel", "Tally", L"");
const IntModelProperty TriggerSummaryViewModel::TriggerClauseViewModel::ColorProperty("TriggerClauseViewModel", "Color", 0);

enum TriggerSummaryViewModel::TriggerClauseViewModel::TriggerClauseType : int
{
    None = 0,
    Is,             // direct equality comparison (=)
    IsNot,          // direct inequality comparison (!=)
    Comparison,     // open-ended comparison (> >= < <=)
    AlwaysTrue,     // logically impossible to ever be false
    AlwaysFalse,    // logically impossible to ever be true
    Changed,        // value differs from its delta
    HasntChanged,   // value doesn't differ from its delta
    ChangedTo,      // direct equality comparison (=) with a delta check
    ChangedFrom,    // direct inequality comparison (!=) with a delta check
    InRange,        // between two values (inclusive)
    NotInRange,     // outside of two values (exclusive)
};

using TriggerClauseType = TriggerSummaryViewModel::TriggerClauseViewModel::TriggerClauseType;

static std::wstring EnumValueFromText(std::wstring_view sEnumText, ra::data::Memory::Size nSize);

static constexpr bool IsChangeType(TriggerClauseType nType)
{
    switch (nType)
    {
        case TriggerClauseType::Changed:
        case TriggerClauseType::ChangedTo:
        case TriggerClauseType::ChangedFrom:
            // these are all specific checks of a memory address and its delta.
            // as such, they'll only be true on the frame they change.
            return true;

        default:
            return false;
    }
}

static bool IsSameMemoryReference(const rc_operand_t& pOperand1, const rc_operand_t& pOperand2) noexcept
{
    // rc_operands_are_equal will fail if the memref access type (memory/delta/prior/bcd) differs.
    // We want to leverage all the other logic in rc_operands_are_equal, so if we're comparing
    // different types of memory accesses, clone the operand and sync the memref access so we
    // call still call rc_operands_are_equal.
    if (pOperand1.type == pOperand2.type)
        return rc_operands_are_equal(&pOperand1, &pOperand2);

    if (rc_operand_type_is_memref(pOperand1.type) && rc_operand_type_is_memref(pOperand2.type))
    {
        rc_operand_t pOperand3;
        memcpy(&pOperand3, &pOperand2, sizeof(pOperand3));
        pOperand3.type = pOperand1.type;
        return rc_operands_are_equal(&pOperand1, &pOperand3);
    }

    return false;
}

static void GetWords(const std::wstring_view svReference, std::vector<std::wstring_view>& vWords)
{
    for (size_t nStart = 0; nStart < svReference.length(); ++nStart)
    {
        const wchar_t c = svReference.at(nStart);
        if (!ra::util::String::IsAlNum(c))
            continue;

        auto nEnd = nStart + 1;
        if (nEnd > svReference.length())
            break;

        for (; nEnd < svReference.length(); ++nEnd)
        {
            const wchar_t c2 = svReference.at(nEnd);
            if (!ra::util::String::IsAlNum(c2))
            {
                // If it's an apostrophe followed by a letter, it's a contraction - allow it through.
                // Otherwise, break on any non-alphanumeric character.
                if (c2 != '\'' || nEnd + 1 == svReference.length())
                    break;

                const wchar_t c3 = svReference.at(nEnd + 1);
                if (!ra::util::String::IsAlpha(c3))
                    break;

                ++nEnd;
            }
        }

        const auto svWord = svReference.substr(nStart, nEnd - nStart);
        vWords.push_back(svWord);

        nStart = nEnd;
    }
}

static void MergeReferences(TriggerSummaryViewModel::TriggerClauseViewModel& pClause1, const TriggerSummaryViewModel::TriggerClauseViewModel& pClause2)
{
    std::wstring sMerged;
    std::vector<std::wstring_view> vWords1, vWords2;
    GetWords(pClause1.GetReference(), vWords1);
    GetWords(pClause2.GetReference(), vWords2);

    for (const auto svWord : vWords1)
    {
        if (std::find(vWords2.begin(), vWords2.end(), svWord) != vWords2.end())
        {
            if (!sMerged.empty())
                sMerged.push_back(' ');

            sMerged.append(svWord);
        }
    }

    if (!sMerged.empty())
        pClause1.SetReference(sMerged);
}

static void ParseRanges(std::vector<std::pair<uint32_t, uint32_t>>& vRanges, const std::wstring& sIndices)
{
    const std::wstring_view sRemaining = sIndices;
    size_t nStartIndex = 0;
    size_t nCommaIndex;
    do
    {
        nCommaIndex = sRemaining.find(',', nStartIndex);
        const auto sRange = sRemaining.substr(nStartIndex, nCommaIndex);

        const auto nDashIndex = sRange.find('-');
        if (nDashIndex == std::wstring::npos)
        {
            const uint32_t nValue = ra::util::String::ParseUInt32(sRange);
            vRanges.push_back({ nValue, nValue });
        }
        else
        {
            const uint32_t nStart = ra::util::String::ParseUInt32(sRange.substr(0, nDashIndex));
            const uint32_t nEnd = ra::util::String::ParseUInt32(sRange.substr(nDashIndex + 1));
            vRanges.push_back({ nStart, nEnd });
        }

        if (nCommaIndex == std::wstring::npos)
            break;

        nStartIndex = nCommaIndex + 1;
    } while (nStartIndex < sRemaining.length());
}

static void MergeIndices(TriggerSummaryViewModel::TriggerClauseViewModel& pClause1, const TriggerSummaryViewModel::TriggerClauseViewModel& pClause2)
{
    std::vector<std::pair<uint32_t, uint32_t>> vRanges;
    ParseRanges(vRanges, pClause1.GetIndices());
    ParseRanges(vRanges, pClause2.GetIndices());

    std::sort(vRanges.begin(), vRanges.end(), [](const std::pair<uint32_t, uint32_t>& a, const std::pair<uint32_t, uint32_t>& b) {
        return a.first < b.first;
    });

    uint32_t nStart = 0xFFFFFFFF;
    uint32_t nEnd = nStart;

    std::wstring sNewIndices;
    for (const auto& pRange : vRanges)
    {
        if (pRange.first == nEnd || pRange.first == nEnd + 1)
        {
            nEnd = pRange.second;
        }
        else
        {
            if (nStart != 0xFFFFFFFF)
            {
                sNewIndices.append(std::to_wstring(nStart));
                if (nStart != nEnd)
                {
                    sNewIndices.push_back(L'-');
                    sNewIndices.append(std::to_wstring(nEnd));
                }

                sNewIndices.push_back(L',');
            }

            nStart = pRange.first;
            nEnd = pRange.second;
        }
    }

    sNewIndices.append(std::to_wstring(nStart));
    if (nStart != nEnd)
    {
        sNewIndices.push_back(L'-');
        sNewIndices.append(std::to_wstring(nEnd));
    }

    pClause1.SetIndices(sNewIndices);
}

static void MergeAddSourceIndices(TriggerSummaryViewModel::TriggerClauseViewModel& pIndexClause,
    const TriggerSummaryViewModel::TriggerClauseViewModel& pPreviousClause,
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause)
{
    if (&pIndexClause == &pPreviousClause)
    {
        // pPreviousClause is about to get removed, merge indices into pClause.
        MergeIndices(pClause, pIndexClause);
    }
    else
    {
        // AndNext/OrNext chain. Merge indices into pIndexClause and copy AND/OR to pClause.
        MergeIndices(pIndexClause, pClause);
        pClause.SetIndices(pPreviousClause.GetIndices());
    }
}

bool TriggerSummaryViewModel::MergeClauses(TriggerSummaryViewModel::TriggerClauseViewModel& pClause,
    const TriggerSummaryViewModel::TriggerClauseViewModel& pDiscardClause,
    gsl::index nDiscardIndex, TriggerClauseType nNewType, const std::wstring& sNewOperation)
{
    pClause.SetOperation(sNewOperation);
    pClause.nType = nNewType;
    MergeIndices(pClause, pDiscardClause);
    m_vClauses.RemoveAt(nDiscardIndex);
    return true;
}


bool TriggerSummaryViewModel::MergeRange(
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause1,
    const TriggerSummaryViewModel::TriggerClauseViewModel& pClause2,
    gsl::index nIndex2, uint8_t nMergeType)
{
    if (pClause1.pCondition->operand1.type != pClause2.pCondition->operand1.type ||
        !rc_operand_is_memref(&pClause1.pCondition->operand1) ||
        pClause1.pCondition->operand2.type != RC_OPERAND_CONST ||
        pClause2.pCondition->operand2.type != RC_OPERAND_CONST ||
        !IsSameMemoryReference(pClause1.pCondition->operand1, pClause2.pCondition->operand1))
    {
        return false;
    }

    uint32_t nLow = 0xFFFFFFFF;
    uint32_t nHigh = 0;

    switch (pClause1.pCondition->oper)
    {
        case RC_OPERATOR_GT:
            nLow = pClause1.pCondition->operand2.value.num + 1;
            break;
        case RC_OPERATOR_GE:
            nLow = pClause1.pCondition->operand2.value.num;
            break;
        case RC_OPERATOR_LT:
            nHigh = pClause1.pCondition->operand2.value.num - 1;
            break;
        case RC_OPERATOR_LE:
            nHigh = pClause1.pCondition->operand2.value.num;
            break;
        default:
            return false;
    }

    switch (pClause2.pCondition->oper)
    {
        case RC_OPERATOR_GT:
            if (nLow != 0xFFFFFFFF)
                return false;
            nLow = pClause2.pCondition->operand2.value.num + 1;
            break;
        case RC_OPERATOR_GE:
            if (nLow != 0xFFFFFFFF)
                return false;
            nLow = pClause2.pCondition->operand2.value.num;
            break;
        case RC_OPERATOR_LT:
            if (nHigh != 0)
                return false;
            nHigh = pClause2.pCondition->operand2.value.num - 1;
            break;
        case RC_OPERATOR_LE:
            if (nHigh != 0)
                return false;
            nHigh = pClause2.pCondition->operand2.value.num;
            break;
        default:
            return false;
    }

    const auto nNewOperation = (nLow <= nHigh) ? TriggerClauseType::InRange : TriggerClauseType::NotInRange;
    if (nLow > nHigh)
    {
        if (nMergeType != RC_CONDITION_OR_NEXT)
            return false;

        std::swap(nLow, nHigh); // <=2 || >=5   =>  !(>=3 && <=4)
        nHigh--;
        nLow++;
    }
    else
    {
        if (nMergeType != RC_CONDITION_AND_NEXT)
            return false;
    }

    std::wstring sNewOperation;
    switch (pClause1.pCondition->operand1.type)
    {
        case RC_OPERAND_DELTA:
            sNewOperation = (nNewOperation == TriggerClauseType::InRange) ? L"was" : L"was not";
            break;

        case RC_OPERAND_PRIOR:
            sNewOperation = (nNewOperation == TriggerClauseType::InRange) ? L"was just" : L"was not just";
            break;

        default:
            sNewOperation = (nNewOperation == TriggerClauseType::InRange) ? L"is" : L"is not";
            break;
    }

    const auto *pValueNote = dynamic_cast<const ra::data::models::ValueMemoryNoteModel*>(pClause1.pNote1);
    if (pValueNote)
    {
        const auto nSize = ra::data::Memory::SizeFromRcheevosSize(pClause1.pCondition->operand1.size);
        std::wstring sValues;
        for (uint32_t i = nLow; i <= nHigh; ++i)
        {
            const auto pValueText = pValueNote->GetEnumText(i);
            if (pValueText.empty())
            {
                sValues.clear();
                break;
            }

            sValues.append(EnumValueFromText(pValueText, nSize));
            sValues.append(L" | ");
        }

        if (!sValues.empty())
        {
            // remove last " | "
            sValues.pop_back();
            sValues.pop_back();
            sValues.pop_back();

            pClause1.SetTarget(sValues);

            sNewOperation.append(L" any of");
            return MergeClauses(pClause1, pClause2, nIndex2, nNewOperation, sNewOperation);
        }
    }

    pClause1.SetTarget(ra::util::String::Printf(L"%u-%u", nLow, nHigh));

    sNewOperation.append(L" in range");
    return MergeClauses(pClause1, pClause2, nIndex2, nNewOperation, sNewOperation);
}

bool TriggerSummaryViewModel::MergeChangedToFrom(
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause1,
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause2,
    gsl::index nIndex1, gsl::index nIndex2)
{
    if (pClause1.pCondition->operand1.size >= RC_MEMSIZE_BIT_0 &&
        pClause1.pCondition->operand1.size <= RC_MEMSIZE_BIT_7)
    {
        // differing bit values is just a toggle
        if (pClause1.pCondition->operand2.type == RC_OPERAND_CONST &&
            pClause2.pCondition->operand2.type == RC_OPERAND_CONST &&
            pClause1.pCondition->operand2.value.num != pClause2.pCondition->operand2.value.num)
        {
            if (pClause1.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
            {
                // a == n && da == ~n
                return MergeClauses(pClause1, pClause2, nIndex2, TriggerClauseType::ChangedTo, L"changed to");
            }
            else if (pClause2.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
            {
                // da == ~n && a == n
                return MergeClauses(pClause2, pClause1, nIndex1, TriggerClauseType::ChangedTo, L"changed to");
            }

            return false;
        }
    }

    // Differing non-bit values have to report both the before and after expectations.
    // If the before has a hit target, use is/was; otherwise, use changed from/to.
    if (pClause1.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
    {
        pClause1.nType = TriggerClauseType::ChangedTo;
        if (pClause1.pCondition->required_hits != 0)
            pClause1.SetOperation(L"was");
        else if (pClause2.pCondition->required_hits == 0)
            pClause1.SetOperation(L"changed to");
    }
    else
    {
        pClause1.nType = TriggerClauseType::ChangedFrom;
        pClause1.SetOperation(L"changed from");
    }

    if (pClause2.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
    {
        pClause2.nType = TriggerClauseType::ChangedTo;
        if (pClause2.pCondition->required_hits != 0)
            pClause2.SetOperation(L"was");
        else if (pClause1.pCondition->required_hits == 0)
            pClause2.SetOperation(L"changed to");
    }
    else
    {
        pClause2.nType = TriggerClauseType::ChangedFrom;
        pClause2.SetOperation(L"changed from");
    }

    return false;
}

bool TriggerSummaryViewModel::MergeClauses(
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause1,
    TriggerSummaryViewModel::TriggerClauseViewModel& pClause2,
    gsl::index nIndex1, gsl::index nIndex2)
{
    if (pClause1.pCondition->type != pClause2.pCondition->type)
        return false;

    if (pClause1.nType == TriggerClauseType::Is)
    {
        if (pClause2.nType == TriggerClauseType::IsNot)
        {
            if (IsSameMemoryReference(pClause1.pCondition->operand2, pClause2.pCondition->operand2))
            {
                if (pClause1.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
                {
                    // a == x && da != x
                    return MergeClauses(pClause1, pClause2, nIndex2, TriggerClauseType::ChangedTo, L"changed to");
                }
                else if (pClause2.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
                {
                    // da == x && a != x
                    return MergeClauses(pClause2, pClause1, nIndex1, TriggerClauseType::ChangedFrom, L"changed from");
                }

                return false;
            }

            // a == x && a != y  ~>  a == x
            m_vClauses.RemoveAt(nIndex2);
            return true;
        }
        else if (pClause2.nType == TriggerClauseType::Comparison &&
                 pClause1.pCondition->operand1.memref_access_type == RC_OPERAND_ADDRESS)
        {
            if (IsSameMemoryReference(pClause1.pCondition->operand2, pClause2.pCondition->operand2))
            {
                if (pClause2.pCondition->oper == RC_OPERATOR_LT)
                {
                    // a == x && da < x
                    return MergeClauses(pClause1, pClause2, nIndex2, TriggerClauseType::ChangedTo, L"increased to");
                }
                else if (pClause2.pCondition->oper == RC_OPERATOR_GT)
                {
                    // a == x && da > x
                    return MergeClauses(pClause1, pClause2, nIndex2, TriggerClauseType::ChangedTo, L"decreased to");
                }
            }
        }
        else if (pClause2.nType == TriggerClauseType::Is)
        {
            return MergeChangedToFrom(pClause1, pClause2, nIndex1, nIndex2);
        }
    }
    else if (pClause2.nType == TriggerClauseType::Is)
    {
        return MergeClauses(pClause2, pClause1, nIndex2, nIndex1);
    }
    else if (pClause1.nType == TriggerClauseType::Comparison && pClause2.nType == TriggerClauseType::Comparison)
    {
        if (MergeRange(pClause1, pClause2, nIndex2, RC_CONDITION_AND_NEXT))
            return true;
    }

    return false;
}

static constexpr bool IsValueCharacter(wchar_t c)
{
    if (ra::util::String::IsHexDigit(c))
        return true;
    if (ra::util::String::IsSpace(c))
        return true;
    if (c == 'h' || c == 'H' || c == 'x' || c == '-')
        return true;
    return false;
}

static std::wstring EnumValueFromText(std::wstring_view sEnumText, ra::data::Memory::Size nSize)
{
    const auto nSplit = sEnumText.find_first_of(L"=:");
    auto sEnumDescription = sEnumText.substr(nSplit + 1);

    uint32_t nLow = 0, nHigh = 0;
    if (ra::data::Memory::SizeBits(nSize) < 8 &&
        ra::data::models::ValueMemoryNoteModel::ParseBitRange(sEnumText.substr(0, nSplit), nLow, nHigh))
    {
        // Left side is a bit size, assume the right side is the text.
    }
    else
    {
        for (size_t i = 0; i < nSplit; ++i)
        {
            if (!IsValueCharacter(sEnumText.at(i)))
            {
                // Left side is not a value, assume it's the text.
                sEnumDescription = sEnumText.substr(0, nSplit);
                break;
            }
        }
    }

    auto nIndex = sEnumDescription.find_first_not_of(L" \t\n\r");
    if (nIndex != 0 && nIndex != std::string::npos)
        sEnumDescription = sEnumDescription.substr(nIndex);

    nIndex = sEnumDescription.find_last_not_of(L" \t\n\r");
    if (nIndex < sEnumDescription.length() - 1)
        sEnumDescription = sEnumDescription.substr(0, nIndex);

    return std::wstring(sEnumDescription);
}

static void HandleOperation(TriggerSummaryViewModel::TriggerClauseViewModel& pClause, uint8_t nOperation)
{
    std::wstring sOperation;
    if (rc_operand_is_memref(&pClause.pCondition->operand1))
    {
        switch (pClause.pCondition->operand1.type)
        {
            case RC_OPERAND_ADDRESS:
                sOperation = L"is";
                break;

            case RC_OPERAND_PRIOR:
                sOperation = L"was";
                break;

            case RC_OPERAND_DELTA:
                sOperation = L"last frame was";
                break;
        }
    }
    else
    {
        sOperation = L"is";
    }

    switch (nOperation)
    {
        case RC_OPERATOR_EQ:
            pClause.nType = TriggerClauseType::Is;
            break;

        case RC_OPERATOR_NE:
            sOperation += L" not";
            pClause.nType = TriggerClauseType::IsNot;
            break;

        case RC_OPERATOR_GE:
            sOperation += L" at least";
            pClause.nType = TriggerClauseType::Comparison;
            break;

        case RC_OPERATOR_GT:
            sOperation += L" greater than";
            pClause.nType = TriggerClauseType::Comparison;
            break;

        case RC_OPERATOR_LE:
            sOperation += L" at most";
            pClause.nType = TriggerClauseType::Comparison;
            break;

        case RC_OPERATOR_LT:
            sOperation += L" less than";
            pClause.nType = TriggerClauseType::Comparison;
            break;
    }

    pClause.SetOperation(sOperation);
}

static std::wstring OperandToString(const rc_operand_t& pOperand)
{
    switch (pOperand.type)
    {
        case RC_OPERAND_CONST:
            return std::to_wstring(pOperand.value.num);

        case RC_OPERAND_ADDRESS:
        case RC_OPERAND_DELTA:
        case RC_OPERAND_PRIOR:
        {
            const auto& pMemoryContext = ra::services::ServiceLocator::Get<ra::context::IEmulatorMemoryContext>();
            return ra::util::String::Widen(pMemoryContext.FormatAddress(pOperand.value.memref->address));
        }

        default:
            return L"???";
    }
}

static void HandleTally(TriggerSummaryViewModel::TriggerClauseViewModel& pClause, const rc_condition_t& pCondition)
{
    if (pCondition.required_hits == 1)
    {
        if (pCondition.type != RC_CONDITION_RESET_IF)
            pClause.SetTally(L"once");
    }
    else if (pCondition.required_hits > 1)
    {
        if (!IsChangeType(pClause.nType))
            pClause.SetTally(ra::util::String::Printf(L"for %u frames", pCondition.required_hits));
        else if (pCondition.required_hits == 2)
            pClause.SetTally(L"twice");
        else
            pClause.SetTally(ra::util::String::Printf(L"%u times", pCondition.required_hits));
    }
}

bool TriggerSummaryViewModel::HandlePreviousType(TriggerSummaryViewModel::TriggerClauseViewModel& pClause,
    uint8_t nPreviousType, ViewModelCollection<TriggerSummaryViewModel::TriggerClauseViewModel>& vClauses)
{
    switch (nPreviousType)
    {
        case RC_CONDITION_OR_NEXT:
        case RC_CONDITION_AND_NEXT:
        case RC_CONDITION_ADD_SOURCE:
        case RC_CONDITION_SUB_SOURCE:
            // These combining conditions will be combined below.
            break;

        default:
            return false;
    }

    // Find the clause containing the index range.
    TriggerClauseViewModel* pPreviousClause = nullptr;
    TriggerClauseViewModel* pIndexClause = nullptr;
    gsl::index nClauseIndex = -1;
    for (gsl::index nIndex = vClauses.Count() - 1; nIndex > 0; --nIndex)
    {
        if (vClauses.GetItemAt(nIndex) == &pClause)
        {
            nClauseIndex = nIndex;
            pPreviousClause = vClauses.GetItemAt(nIndex - 1);
            Expects(pPreviousClause != nullptr);

            // Attempt to merge "A == 3 || A == 4" into "A in range 3-4"
            if (MergeRange(*pPreviousClause, pClause, nIndex, nPreviousType))
                return true;

            // AndNext and OrNext put AND and OR into the index field, so find the first element of the chain that actually has indices.
            pIndexClause = pPreviousClause;
            for (--nIndex; nIndex >= 0; --nIndex)
            {
                auto* pParentClause = vClauses.GetItemAt(nIndex);
                if (pParentClause && !rc_condition_is_combining(pParentClause->pCondition))
                    break;

                pIndexClause = pParentClause;
            }
            break;
        }
    }

    if (!pPreviousClause || !pIndexClause)
        return false;

    // Perform the merge.
    switch (nPreviousType)
    {
        case RC_CONDITION_SUB_SOURCE:
            // B - dB = 2  =>  B increased by 2
            // db - B = 2  =>  B decreased by 2
            if (pPreviousClause->pCondition->oper == RC_OPERATOR_NONE &&
                rc_operand_is_memref(&pClause.pCondition->operand1) &&
                pClause.pCondition->operand1.value.memref->value.memref_type == RC_MEMREF_TYPE_MODIFIED_MEMREF)
            {
                GSL_SUPPRESS_TYPE1 const auto* pModifiedMemref =
                    reinterpret_cast<const rc_modified_memref_t*>(pClause.pCondition->operand1.value.memref);

                if (IsSameMemoryReference(pModifiedMemref->modifier, pPreviousClause->pCondition->operand1))
                {
                    std::wstring sNewOperation;

                    if (pPreviousClause->pCondition->operand1.type == RC_OPERAND_DELTA &&
                        pModifiedMemref->modifier.type == RC_OPERAND_ADDRESS)
                    {
                        sNewOperation = L"increased by";
                    }
                    else if (pPreviousClause->pCondition->operand1.type == RC_OPERAND_ADDRESS &&
                        pModifiedMemref->modifier.type == RC_OPERAND_DELTA)
                    {
                        sNewOperation = L"decreased by";
                    }

                    if (!sNewOperation.empty())
                    {
                        switch (pClause.pCondition->oper)
                        {
                            case RC_OPERATOR_NE:
                                sNewOperation += L" anything but";
                                break;

                            case RC_OPERATOR_GE:
                                sNewOperation += L" at least";
                                break;

                            case RC_OPERATOR_GT:
                                sNewOperation += L" more than";
                                break;

                            case RC_OPERATOR_LE:
                                sNewOperation += L" at most";
                                break;

                            case RC_OPERATOR_LT:
                                sNewOperation += L" less than";
                                break;
                        }

                        pClause.SetOperation(sNewOperation);

                        MergeAddSourceIndices(*pIndexClause, *pPreviousClause, pClause);

                        pClause.nType = TriggerClauseType::Changed;
                        HandleTally(pClause, *pClause.pCondition);

                        m_vClauses.RemoveAt(nClauseIndex - 1);
                        return true;
                    }
                }
            }

            _FALLTHROUGH; /* to RC_CONDITION_ADD_SOURCE */

        case RC_CONDITION_ADD_SOURCE:
            // Merge into pClause.
            MergeReferences(pClause, *pPreviousClause);
            if (!ra::util::String::StartsWith(pClause.GetReference(), L"Sum of "))
                pClause.SetReference(L"Sum of " + pClause.GetReference());

            MergeAddSourceIndices(*pIndexClause, *pPreviousClause, pClause);
 
            // Discard pPreviousClause.
            vClauses.RemoveAt(nClauseIndex - 1);

            // Return false so caller will try to merge comparison with delta.
            return false;

        case RC_CONDITION_AND_NEXT:
            MergeIndices(*pIndexClause, pClause);
            pClause.SetIndices(L"AND");
            break;

        case RC_CONDITION_OR_NEXT:
            MergeIndices(*pIndexClause, pClause);
            pClause.SetIndices(L"OR");
            break;

        default:
            break;
    }

    return true;
}

static void HandleCompareMemoryReferenceToSelf(TriggerSummaryViewModel::TriggerClauseViewModel& pClause, const rc_condition_t& pCondition)
{
    pClause.SetTarget(L"");

    if (pCondition.operand1.memref_access_type == pCondition.operand2.memref_access_type)
    {
        switch (pCondition.oper)
        {
            case RC_OPERATOR_EQ:
            case RC_OPERATOR_GE:
            case RC_OPERATOR_LE:
                // delta = delta  ~>  always true
                pClause.SetOperation(L"unimportant");
                pClause.nType = TriggerClauseType::AlwaysTrue;
                break;

            case RC_OPERATOR_NE:
            case RC_OPERATOR_GT:
            case RC_OPERATOR_LT:
                // delta != delta  ~>  always false
                pClause.SetOperation(L"invalid");
                pClause.nType = TriggerClauseType::AlwaysFalse;
                break;
        }
    }
    else
    {
        switch (pCondition.oper)
        {
            case RC_OPERATOR_EQ:
                pClause.SetOperation(L"hasn't changed");
                pClause.nType = TriggerClauseType::HasntChanged;
                break;

            case RC_OPERATOR_NE:
                pClause.SetOperation(L"changed");
                pClause.nType = TriggerClauseType::Changed;
                break;

            case RC_OPERATOR_LT:
                pClause.SetOperation(pCondition.operand1.memref_access_type == RC_OPERAND_ADDRESS
                    ? L"decreased"   // val < delta
                    : L"increased"); // delta < val
                pClause.nType = TriggerClauseType::Changed;
                break;

            case RC_OPERATOR_GT:
                pClause.SetOperation(pCondition.operand1.memref_access_type == RC_OPERAND_ADDRESS
                    ? L"increased"   // val > delta
                    : L"decreased"); // delta > val
                pClause.nType = TriggerClauseType::Changed;
                break;

            case RC_OPERATOR_LE:
                pClause.SetOperation(pCondition.operand1.memref_access_type == RC_OPERAND_ADDRESS
                    ? L"did not increase"   // val <= delta
                    : L"did not decrease"); // delta <= val
                pClause.nType = TriggerClauseType::Changed;
                break;

            case RC_OPERATOR_GE:
                pClause.SetOperation(pCondition.operand1.memref_access_type == RC_OPERAND_ADDRESS
                    ? L"did not decrease"   // val >= delta
                    : L"did not increase"); // delta >= val
                pClause.nType = TriggerClauseType::Changed;
                break;
        }
    }
}

void TriggerSummaryViewModel::InitializeFrom(const rc_condset_t& pCondSet)
{
    uint32_t nFirstIndex = 0;
    uint32_t nLastIndex = 0;
    uint8_t nPreviousType = 0;

    const auto* pMemoryNotes = ra::services::ServiceLocator::Get<ra::data::context::GameContext>().Assets().FindMemoryNotes();

    const auto* pCondition = pCondSet.conditions;
    for (; pCondition; pCondition = pCondition->next)
    {
        auto& pClause = m_vClauses.Add();

        // group AddAddress chain together
        nFirstIndex = nLastIndex + 1;
        nLastIndex = nFirstIndex;
        if (pCondition->type == RC_CONDITION_ADD_ADDRESS)
        {
            do
            {
                nLastIndex++;
                pCondition = pCondition->next;
            } while (pCondition && pCondition->type == RC_CONDITION_ADD_ADDRESS);

            if (!pCondition)
            {
                m_vClauses.RemoveAt(m_vClauses.Count() - 1);
                break;
            }

            pClause.SetIndices(ra::util::String::Printf(L"%u-%u", nFirstIndex, nLastIndex));
        }
        else
        {
            pClause.SetIndices(std::to_wstring(nFirstIndex));
        }

        pClause.pCondition = pCondition;

        // get note for left operand
        if (pMemoryNotes && rc_operand_is_memref(&pCondition->operand1))
        {
            if (nFirstIndex != nLastIndex)
            {
                std::vector<ra::data::util::IndirectNoteResolver::Node> vParentChain;
                const ra::data::util::IndirectNoteResolver pResolver(*pMemoryNotes);
                pResolver.ResolveOperand(*pCondition, true, vParentChain);
                if (!vParentChain.empty())
                    pClause.pNote1 = vParentChain.back().pNote;
            }

            if (!pClause.pNote1)
                pClause.pNote1 = pMemoryNotes->FindNote(pCondition->operand1.value.memref->address);
        }

        if (pClause.pNote1)
        {
            const auto* pValueNote = dynamic_cast<const ra::data::models::ValueMemoryNoteModel*>(pClause.pNote1);
            const auto nSize = ra::data::Memory::SizeFromRcheevosSize(pCondition->operand1.size);
            const auto pSubNote = pValueNote ? pValueNote->GetSubNote(nSize) : L"";
            if (!pSubNote.empty())
                pClause.SetReference(EnumValueFromText(pSubNote, nSize));
            else
                pClause.SetReference(pClause.pNote1->GetSummary());
        }
        else
        {
            pClause.SetReference(OperandToString(pCondition->operand1));
        }

        // set operation string
        HandleOperation(pClause, pCondition->oper);

        if (rc_operand_is_memref(&pCondition->operand2))
        {
            if (pCondition->operand1.value.memref == pCondition->operand2.value.memref)
            {
                // comparing value to itself
                HandleCompareMemoryReferenceToSelf(pClause, *pCondition);
                HandleTally(pClause, *pCondition);
                continue;
            }
            else
            {
                // get note for right operand
                if (pMemoryNotes && rc_operand_is_memref(&pCondition->operand2))
                {
                    if (nFirstIndex != nLastIndex)
                    {
                        std::vector<ra::data::util::IndirectNoteResolver::Node> vParentChain;
                        const ra::data::util::IndirectNoteResolver pResolver(*pMemoryNotes);
                        pResolver.ResolveOperand(*pCondition, false, vParentChain);
                        if (!vParentChain.empty())
                            pClause.pNote2 = vParentChain.back().pNote;
                    }

                    if (!pClause.pNote2)
                        pClause.pNote2 = pMemoryNotes->FindNote(pCondition->operand2.value.memref->address);
                }

                if (pClause.pNote2)
                {
                    const auto* pValueNote = dynamic_cast<const ra::data::models::ValueMemoryNoteModel*>(pClause.pNote2);
                    const auto nSize = ra::data::Memory::SizeFromRcheevosSize(pCondition->operand2.size);
                    const auto pSubNote = pValueNote ? pValueNote->GetSubNote(nSize) : L"";
                    if (!pSubNote.empty())
                        pClause.SetTarget(EnumValueFromText(pSubNote, nSize));
                    else
                        pClause.SetTarget(pClause.pNote2->GetSummary());

                    if (pClause.pNote2)
                    {
                        auto sOperation = pClause.GetOperation();
                        if (sOperation == L"is")
                            sOperation = L"equals";
                        else if (sOperation == L"is not")
                            sOperation = L"does not equal";

                        if (pCondition->operand2.type == RC_OPERAND_DELTA)
                            sOperation += L" last frame of";
                        else if (pCondition->operand2.type == RC_OPERAND_PRIOR)
                            sOperation += L" previous value of";

                        pClause.SetOperation(sOperation);
                    }
                }
                else
                {
                    pClause.SetTarget(OperandToString(pCondition->operand2));
                }
            }
        }
        else if (pClause.pNote1)
        {
            // right is a constant
            auto nTarget = pCondition->operand2.value.num;

            // better to match equality than bounds
            if (nTarget == 1 && pCondition->oper == RC_OPERATOR_LT)
            {
                // a < 1  ~>  a == 0
                nTarget = 0;
                HandleOperation(pClause, RC_OPERATOR_EQ);
            }
            else if (nTarget == 0 && pCondition->oper == RC_OPERATOR_GT)
            {
                // a > 0  ~>  a != 0
                HandleOperation(pClause, RC_OPERATOR_NE);
            }

            // look for enum value in note
            const auto* pValueNote = dynamic_cast<const ra::data::models::ValueMemoryNoteModel*>(pClause.pNote1);
            const auto nSize = ra::data::Memory::SizeFromRcheevosSize(pCondition->operand2.size);
            const auto pEnumText = pValueNote ? pValueNote->GetEnumText(nTarget) : L"";
            if (!pEnumText.empty())
                pClause.SetTarget(EnumValueFromText(pEnumText, nSize));
            else
                pClause.SetTarget(std::to_wstring(nTarget));
        }
        else
        {
            pClause.SetTarget(OperandToString(pCondition->operand2));
        }

        // handle hit targets
        HandleTally(pClause, *pCondition);

        // Handle previous type will merge some combining clauses.
        // If it doesn't and the clause is not a combining clause, check for logical merges.
        if (!HandlePreviousType(pClause, nPreviousType, m_vClauses) &&
            !rc_condition_is_combining(pClause.pCondition))
        {
            // attempt to merge any other conditions comparing the same address (i.e. A>4 && A<6 => A between 4 and 6)
            if (rc_operand_is_memref(&pCondition->operand1))
            {
                for (gsl::index nIndex = 0; nIndex < gsl::narrow_cast<gsl::index>(m_vClauses.Count()) - 1; ++nIndex)
                {
                    auto* pOtherClause = m_vClauses.GetItemAt(nIndex);
                    if (pOtherClause && IsSameMemoryReference(pCondition->operand1, pOtherClause->pCondition->operand1))
                    {
                        if (MergeClauses(*pOtherClause, pClause, nIndex, m_vClauses.Count() - 1))
                            break;
                    }
                }
            }
        }

        nPreviousType = pCondition->type;
    }
}

enum class TriggerClauseBucket
{
    None,
    Trigger,
    Ongoing,
    Unless,
    Start,
    Restart,
    Unimportant,
    Conflicting,
    Chained,

    Count,
};

static TriggerClauseBucket DetermineBucket(const TriggerSummaryViewModel::TriggerClauseViewModel& pClause)
{
    auto nBucket = TriggerClauseBucket::Ongoing;

    switch (pClause.nType)
    {
        default:
            // anything that is only true for one frame should be classified as a trigger.
            if (IsChangeType(pClause.nType))
                nBucket = TriggerClauseBucket::Trigger;
            break;

        case TriggerClauseType::AlwaysTrue:
            nBucket = TriggerClauseBucket::Unimportant;
            break;

        case TriggerClauseType::AlwaysFalse:
            nBucket = TriggerClauseBucket::Conflicting;
            break;
    }

    switch (pClause.pCondition->type)
    {
        case RC_CONDITION_PAUSE_IF:
            nBucket = TriggerClauseBucket::Unless;
            break;

        case RC_CONDITION_RESET_IF:
            nBucket = TriggerClauseBucket::Restart;
            break;

        case RC_CONDITION_TRIGGER:
            nBucket = TriggerClauseBucket::Trigger;
            break;

        case RC_CONDITION_AND_NEXT:
        case RC_CONDITION_OR_NEXT:
            nBucket = TriggerClauseBucket::Chained;
            break;

        default:
            // Assume once() clauses are start conditions
            if (pClause.pCondition->required_hits == 1)
                nBucket = TriggerClauseBucket::Start;
            break;
    }

    return nBucket;
}

static void CategorizeClauses(std::vector<std::vector<const TriggerSummaryViewModel::TriggerClauseViewModel*>>& vBuckets, const ViewModelCollection<TriggerSummaryViewModel::TriggerClauseViewModel>& vClauses)
{
    for (gsl::index nIndex = 0; nIndex < gsl::narrow_cast<gsl::index>(vClauses.Count()); ++nIndex)
    {
        auto* pClause = vClauses.GetItemAt(nIndex);
        if (!pClause)
            continue;

        gsl::index nChainIndex = nIndex;
        auto nBucket = DetermineBucket(*pClause);
        if (nBucket == TriggerClauseBucket::Chained)
        {
            for (; nIndex < gsl::narrow_cast<gsl::index>(vClauses.Count()); ++nIndex)
            {
                pClause = vClauses.GetItemAt(nIndex);
                if (!pClause)
                    continue;

                nBucket = DetermineBucket(*pClause);
                if (nBucket != TriggerClauseBucket::Chained)
                    break;
            }
        }

        auto& pBucket = vBuckets.at(ra::etoi(nBucket));
        for (; nChainIndex < nIndex; ++nChainIndex)
            pBucket.push_back(vClauses.GetItemAt(nChainIndex));
        pBucket.push_back(pClause);
    }

    // Items with a hit target are thrown into the Start bucket.
    auto& pStartBucket = vBuckets.at(ra::etoi(TriggerClauseBucket::Start));
    if (!pStartBucket.empty())
    {
        if (vBuckets.at(ra::etoi(TriggerClauseBucket::Restart)).empty())
        {
            // If there isn't a ResetIf, move them to the Trigger bucket.
            auto& pTriggerBucket = vBuckets.at(ra::etoi(TriggerClauseBucket::Trigger));
            for (const auto* pClause : pStartBucket)
                pTriggerBucket.push_back(pClause);
            pStartBucket.clear();
        }
    }
}

void TriggerSummaryViewModel::AddHeaders()
{
    std::vector<std::vector<const TriggerClauseViewModel*>> vBuckets(ra::etoi(TriggerClauseBucket::Count));
    CategorizeClauses(vBuckets, m_vClauses);

    const auto& pTheme = ra::services::ServiceLocator::Get<ra::ui::EditorTheme>();

    gsl::index nInsertIndex = 0;
    auto fBuildGroup = [this, &vBuckets, &nInsertIndex](TriggerClauseBucket nBucket, const std::wstring& sHeader, ra::ui::Color nColor)
        {
            const auto& vBucketItems = vBuckets.at(ra::etoi(nBucket));
            if (vBucketItems.empty())
                return;

            auto& vmHeader = m_vClauses.Add();
            vmHeader.SetReference(sHeader);
            vmHeader.SetOperation(L"");
            vmHeader.SetColor(nColor);
            m_vClauses.MoveItem(m_vClauses.Count() - 1, nInsertIndex++);

            for (const auto* pClause : vBucketItems)
            {
                for (gsl::index nIndex = nInsertIndex; nIndex < gsl::narrow_cast<gsl::index>(m_vClauses.Count()); ++nIndex)
                {
                    if (m_vClauses.GetItemAt(nIndex) == pClause)
                    {
                        if (nIndex != nInsertIndex)
                            m_vClauses.MoveItem(nIndex, nInsertIndex);
                        ++nInsertIndex;
                        break;
                    }
                }
            }

            // don't say "do something once" for a single captured hit starting condition
            if (nBucket == TriggerClauseBucket::Start && vBucketItems.size() == 1)
            {
                auto* pItem = m_vClauses.GetItemAt(nInsertIndex - 1);
                if (!pItem || pItem->GetTally() == L"once")
                    pItem->SetTally(L"");
            }
        };

    fBuildGroup(TriggerClauseBucket::Conflicting, L"--- CONFLICTING ---", pTheme.ColorExplainConflicting());

    if (!vBuckets.at(ra::etoi(TriggerClauseBucket::Trigger)).empty())
    {
        fBuildGroup(TriggerClauseBucket::Trigger, L"--- TRIGGER WHEN ---", pTheme.ColorExplainTriggerWhen());
        fBuildGroup(TriggerClauseBucket::Ongoing, L"--- WHILE ---", pTheme.ColorExplainWhile());
    }
    else
    {
        // No trigger clauses. Promote the Ongoing clauses to trigger clauses
        fBuildGroup(TriggerClauseBucket::Ongoing, L"--- TRIGGER WHEN ---", pTheme.ColorExplainTriggerWhen());
    }

    const auto vUnlessItems = vBuckets.at(ra::etoi(TriggerClauseBucket::Unless));
    if (!vUnlessItems.empty())
    {
        const wchar_t* sHeader = vUnlessItems.size() > 1 ? L"--- UNLESS ANY ---" : L"--- UNLESS ---";
        fBuildGroup(TriggerClauseBucket::Unless, sHeader, pTheme.ColorExplainUnless());
    }

    fBuildGroup(TriggerClauseBucket::Start, L"--- STARTING WHEN ---", pTheme.ColorExplainStartingWhen());

    const auto vRestartItems = vBuckets.at(ra::etoi(TriggerClauseBucket::Restart));
    if (!vRestartItems.empty())
    {
        const wchar_t* sHeader = nullptr;
        if (vBuckets.at(ra::etoi(TriggerClauseBucket::Start)).empty())
        {
            // No starting condition. Anything with hit counts was moved into Ongoing bucket.
            sHeader = vRestartItems.size() > 1 ? L"--- RESTART WHEN ANY ---" : L"--- RESTART WHEN ---";
        }
        else
        {
            sHeader = vRestartItems.size() > 1 ? L"--- FAILING WHEN ANY ---" : L"--- FAILING WHEN ---";
        }
        fBuildGroup(TriggerClauseBucket::Restart, sHeader, pTheme.ColorExplainFailingWhen());
    }

    fBuildGroup(TriggerClauseBucket::Unimportant, L"--- IMPOTENT ---", pTheme.ColorExplainImpotent());
}

} // namespace viewmodels
} // namespace ui
} // namespace ra
