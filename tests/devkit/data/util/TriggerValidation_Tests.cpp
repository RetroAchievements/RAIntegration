
#include "data/util/TriggerValidation.hh"

#include "tests/devkit/context/mocks/MockConsoleContext.hh"
#include "tests/devkit/context/mocks/MockEmulatorMemoryContext.hh"
#include "tests/devkit/context/mocks/MockGameContext.hh"
#include "tests/devkit/context/mocks/MockUserContext.hh"
#include "tests/devkit/testutil/AssetAsserts.hh"


namespace ra {
namespace data {
namespace util {
namespace tests {

TEST_CLASS(TriggerValidation_Tests)
{
private:
    void AssertValidation(const std::string& sTrigger, const std::wstring& sExpectedError)
    {
        std::wstring sError;
        const bool bResult = TriggerValidation::Validate(sTrigger, sError, ra::data::models::AssetType::Achievement);
        Assert::AreEqual(sExpectedError, sError);
        Assert::AreEqual(bResult, sExpectedError.empty());
    }

    void AssertLeaderboardValidation(const std::string& sTrigger, const std::wstring& sExpectedError)
    {
        std::wstring sError;
        const bool bResult = TriggerValidation::Validate(sTrigger, sError, ra::data::models::AssetType::Leaderboard);
        Assert::AreEqual(sExpectedError, sError);
        Assert::AreEqual(bResult, sExpectedError.empty());
    }

public:
    TEST_METHOD(TestEmpty)
    {
        AssertValidation("", L"");
    }

    TEST_METHOD(TestValid)
    {
        AssertValidation("0xH1234=1_0xH2345=2S0xH3456=1S0xH3456=2", L"");
    }

    TEST_METHOD(TestLastConditionCombining)
    {
        AssertValidation("0xH1234=1_A:0xH2345=2", L"Condition 2: AddSource condition type expects another condition to follow");
        AssertValidation("0xH1234=1_B:0xH2345=2", L"Condition 2: SubSource condition type expects another condition to follow");
        AssertValidation("0xH1234=1_C:0xH2345=2", L"Condition 2: AddHits condition type expects another condition to follow");
        AssertValidation("0xH1234=1_D:0xH2345=2", L"Condition 2: SubHits condition type expects another condition to follow");
        AssertValidation("0xH1234=1_N:0xH2345=2", L"Condition 2: AndNext condition type expects another condition to follow");
        AssertValidation("0xH1234=1_O:0xH2345=2", L"Condition 2: OrNext condition type expects another condition to follow");
        AssertValidation("0xH1234=1_Z:0xH2345=2", L"Condition 2: ResetNextIf condition type expects another condition to follow");

        AssertValidation("0xH1234=1_A:0xH2345=2S0x3456=1", L"Core Condition 2: AddSource condition type expects another condition to follow");
        AssertValidation("0x3456=1S0xH1234=1_A:0xH2345=2", L"Alt1 Condition 2: AddSource condition type expects another condition to follow");
    }

    TEST_METHOD(TestMiddleConditionCombining)
    {
        AssertValidation("A:0xH1234=1_0xH2345=2", L"");
        AssertValidation("B:0xH1234=1_0xH2345=2", L"");
        AssertValidation("N:0xH1234=1_0xH2345=2", L"");
        AssertValidation("O:0xH1234=1_0xH2345=2", L"");
        AssertValidation("Z:0xH1234=1_0xH2345=2", L"");
    }

    TEST_METHOD(TestAddHitsChainWithoutTarget)
    {
        AssertValidation("C:0xH1234=1_0xH2345=2", L"Condition 2: Final condition in AddHits chain must have a hit target");
        AssertValidation("D:0xH1234=1_0xH2345=2", L"Condition 2: Final condition in AddHits chain must have a hit target");
        AssertValidation("C:0xH1234=1_0xH2345=2.1.", L"");
        AssertValidation("D:0xH1234=1_0xH2345=2.1.", L"");
    }

    TEST_METHOD(TestRangeComparisons)
    {
        AssertValidation("0xH1234>1", L"");

        AssertValidation("0xH1234=255", L"");
        AssertValidation("0xH1234!=255", L"");
        AssertValidation("0xH1234>255", L"Condition 1: Comparison is never true (max 255)");
        AssertValidation("0xH1234>=255", L"");
        AssertValidation("0xH1234<255", L"");
        AssertValidation("0xH1234<=255", L"Condition 1: Comparison is always true (max 255)");

        AssertValidation("R:0xH1234<255_0xH2345=1.1.", L"");
        AssertValidation("R:0xH1234<=255_0xH2345=1.1.", L"Condition 1: Comparison is always true (max 255)");

        AssertValidation("0xH1234=256", L"Condition 1: Comparison is never true (max 255)");
        AssertValidation("0xH1234!=256", L"Condition 1: Comparison is always true (max 255)");
        AssertValidation("0xH1234>256", L"Condition 1: Comparison is never true (max 255)");
        AssertValidation("0xH1234>=256", L"Condition 1: Comparison is never true (max 255)");
        AssertValidation("0xH1234<256", L"Condition 1: Comparison is always true (max 255)");
        AssertValidation("0xH1234<=256", L"Condition 1: Comparison is always true (max 255)");

        AssertValidation("0x 1234>=65535", L"");
        AssertValidation("0x 1234>=65536", L"Condition 1: Comparison is never true (max 65535)");

        AssertValidation("0xW1234>=16777215", L"");
        AssertValidation("0xW1234>=16777216", L"Condition 1: Comparison is never true (max 16777215)");

        AssertValidation("0xX1234>=4294967295", L"");
        AssertValidation("0xX1234>4294967295", L"Condition 1: Comparison is never true (max 4294967295)");

        AssertValidation("0xT1234>=1", L"");
        AssertValidation("0xT1234>1", L"Condition 1: Comparison is never true (max 1)");

        // AddSource max is the sum of all parts (255+255=510)
        AssertValidation("A:0xH1234_0xH1235<510", L"");
        AssertValidation("A:0xH1234_0xH1235<=510", L"Condition 2: Comparison is always true (max 510)");

        // SubSource max is always 0xFFFFFFFF
        AssertValidation("B:0xH1234_0xH1235<510", L"");
        AssertValidation("B:0xH1234_0xH1235<=510", L"");
    }

    TEST_METHOD(TestSizeComparisons)
    {
        AssertValidation("0xH1234>0xH1235", L"");
        AssertValidation("0xH1234>0x 1235", L"Condition 1: Comparing different memory sizes");

        // AddSource chain may compare different sizes without warning as the chain changes the
        // size of the final result.
        AssertValidation("A:0xH1234_0xH1235=0xH2345", L"");
        AssertValidation("A:0xH1234_0xH1235=0x 2345", L"");
    }

    TEST_METHOD(TestAddressRange)
    {
        // basic checks for each side
        ra::context::mocks::MockConsoleContext mockConsoleContext(NES, L"NES");
        Assert::AreEqual(0xFFFFU, mockConsoleContext.MaxAddress());
        AssertValidation("0xH0234>0xH0235", L"");
        AssertValidation("0xH1234>0xH1235", L"Condition 1: Mirror RAM may not be exposed by emulator (address 1234)");
        AssertValidation("0xH12345>0xH0235", L"Condition 1: Address 12345 out of range (max FFFF)");
        AssertValidation("0xH0234>0xH12345", L"Condition 1: Address 12345 out of range (max FFFF)");
        AssertValidation("0xH12345>0xH12345", L"Condition 1: Address 12345 out of range (max FFFF)");
        AssertValidation("0xX0234>h12345", L"");

        // edge cases
        AssertValidation("0xH0000>5", L"");
        AssertValidation("0xHFFFF>5", L"");
        AssertValidation("0xH10000>5", L"Condition 1: Address 10000 out of range (max FFFF)");

        // AddAddress can use really big values for negative offsets, don't flag them.
        AssertValidation("I:0xX0234_0xHFFFFFF00>5", L"");
        AssertValidation("I:0xX0234_0xH0234>5_0xHFFFFFF00>5", L"Condition 3: Address FFFFFF00 out of range (max FFFF)");
    }

    TEST_METHOD(TestAddressRangeArcade)
    {
        // arcade doesn't provide a max address as each game can have a different amount of memory
        // instead, max valid address is determined by how much memory the emulator/core exposes
        ra::context::mocks::MockConsoleContext mockConsoleContext(Arcade, L"Arcade");
        Assert::AreEqual(0U, mockConsoleContext.MaxAddress());
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        unsigned char pMemory[256];
        mockEmulatorMemoryContext.MockMemory(pMemory, sizeof(pMemory));
        Assert::AreEqual({ 256U }, mockEmulatorMemoryContext.TotalMemorySize());

        AssertValidation("0xH12>0xH34", L"");
        AssertValidation("0xH123>0xH34", L"Condition 1: Address 0123 out of range (max 00FF)");
        AssertValidation("0xH12>0xH345", L"Condition 1: Address 0345 out of range (max 00FF)");
        AssertValidation("0xH123>0xH123", L"Condition 1: Address 0123 out of range (max 00FF)");
        AssertValidation("0xX12>h123", L"");

        // edge cases
        AssertValidation("0xH00>5", L"");
        AssertValidation("0xHFF>5", L"");
        AssertValidation("0xH100>5", L"Condition 1: Address 0100 out of range (max 00FF)");
    }

    TEST_METHOD(TestLeaderboardConditionTypes)
    {
        AssertLeaderboardValidation("0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("P:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("R:0xH1234<99_0x2345<50", L"Condition 1: No captured hits to reset");
        AssertLeaderboardValidation("M:0xH1234<99_0x2345<50", L"Measured has no effect in leaderboard triggers");
        AssertLeaderboardValidation("Q:0xH1234<99_0x2345<50", L"Condition 1: MeasuredIf without Measured");
        AssertLeaderboardValidation("Q:0xH1234<99_0x2345<50_M:0x1235=30", L"MeasuredIf has no effect in leaderboard triggers");
        AssertLeaderboardValidation("T:0xH1234<99_0x2345<50", L"Trigger has no effect in leaderboard triggers");
        AssertLeaderboardValidation("A:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("B:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("I:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("C:0xH1234<99_0x2345<50.6.", L"");
        AssertLeaderboardValidation("D:0xH1234<99_0x2345<50.6.", L"");
        AssertLeaderboardValidation("Z:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("N:0xH1234<99_0x2345<50", L"");
        AssertLeaderboardValidation("O:0xH1234<99_0x2345<50", L"");
    }

    TEST_METHOD(TestMemoryNoteSizeComparisons)
    {
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        mockGameContext.SetNote(0x0008, L"[8-bit] Byte address");
        mockGameContext.SetNote(0x0010, L"[16-bit] Word address");
        mockGameContext.SetNote(0x0018, L"[24-bit] TByte address");
        mockGameContext.SetNote(0x0020, L"[32-bit] DWord address");
        mockGameContext.SetNote(0x0028, L"Unsized Byte address");
        mockGameContext.SetNote(0x0030, L"[16-bit BE] BE Word address");
        mockGameContext.SetNote(0x0040, L"[40-bytes] array of words");

        mockGameContext.SetNote(0x0014, L"[16-bit] Server note");
        mockGameContext.MemoryNotes().SetNote(0x0014, L"");       // Locally deleted note

        // valid reads
        AssertValidation("0xH0008>8", L"");
        AssertValidation("0x 0010>8", L"");
        AssertValidation("0xW0018>8", L"");
        AssertValidation("0xX0020>8", L"");
        AssertValidation("0xH0028>8", L"");
        AssertValidation("0xI0030>8", L"");

        // size mismatch
        AssertValidation("0xH0001>8", L"Condition 1: No memory note for address 0001");
        AssertValidation("0xH0010>8", L"Condition 1: 8-bit read of address 0010 differs from memory note size 16-bit");
        AssertValidation("0x 0030>8", L"Condition 1: 16-bit read of address 0030 differs from memory note size 16-bit BE");
        AssertValidation("0x 0010>0x 0008", L"Condition 1: 16-bit read of address 0008 differs from memory note size 8-bit");
        AssertValidation("0x 0028>8", L"Condition 1: 16-bit read of address 0028 differs from implied memory note size 8-bit");

        // bit sizes only require a note exist
        AssertValidation("0xN0008=1", L"");
        AssertValidation("0xS0018=1", L"");
        AssertValidation("0xK0020=1", L"");
        AssertValidation("0xR0028=1", L"");
        AssertValidation("0xN0004=1", L"Condition 1: No memory note for address 0004");
        AssertValidation("0xK0004=1", L"Condition 1: No memory note for address 0004");
        AssertValidation("0xN0014=1", L"Condition 1: No memory note for address 0014");

        // sub-note addresses
        AssertValidation("0xH0009>8", L"Condition 1: No memory note for address 0009");
        AssertValidation("0xH0011>8", L"Condition 1: 8-bit read of address 0011 differs from memory note size 16-bit at address 0010");
        AssertValidation("0xH0040>8", L""); // start of array
        AssertValidation("0xH0052>8", L""); // in array

        mockGameContext.SetNote(0x0080, L"[3x8 bytes] array of structs\r\n|0x04=Field A");
        AssertValidation("0xH0084>8", L""); // struct field in array
        AssertValidation("0xH0094>8", L""); // struct field in array
        AssertValidation("0xH0090>8", L""); // unmentioned struct field in array

        // chained value note
        AssertValidation("A:0xH0008_1=6", L""); // 1 is not an address so it shouldn't matter that it doesn't have a note

        // pointer (PSX mask is 0x00FFFFFF, which can be converted to a 24-bit read)
        ra::context::mocks::MockConsoleContext mockConsoleContext(PlayStation, L"PSX");
        mockGameContext.SetNote(0x10080, L"[32-bit pointer] structured data\n+4=[32-bit] first\n+8=[16-bit] second");
        AssertValidation("I:0xX10080_0xX0004=3", L"");
        AssertValidation("I:0xX10080_0xX0008=3", L"Condition 2: 32-bit read of offset 8 differs from memory note size 16-bit");
        AssertValidation("I:0xX10080_0x 0008=3", L"");
        AssertValidation("I:0xX10080_0xX000C=3", L"Condition 2: No memory note for offset 0c");
        AssertValidation("I:0xW10080_0x 0008=3", L"");
        AssertValidation("I:0xX10080&65535_0x 0008=3", L"Condition 1: Pointer mask is too small for system");
        AssertValidation("I:0xX10080&16777215_0x 0008=3", L"");

        mockGameContext.SetNote(0x10060, L"[32-bit pointer] root\r\n+0x10=[3x8 bytes] array of structs\r\n+|0x04=Field A");
        AssertValidation("I:0xX10060_0xX0014=3", L"Condition 2: 32-bit read of offset 14 differs from implied memory note size 8-bit");
        AssertValidation("I:0xX10060_0xH0014=3", L"");
        AssertValidation("I:0xX10060_0xH0024=3", L"");
        AssertValidation("I:0xX10060_0xH0020=3", L"Condition 2: No memory note for offset 20");
        AssertValidation("K:0xX10060_I:{recall}_0xH0014=3", L"");

        mockGameContext.SetNote(0x10060, L"[32-bit pointer] root\r\n+0x00=[3x8 bytes] array of structs\r\n+|0x04=Field A");
        AssertValidation("I:0xX10060_0xX0004=3", L"Condition 2: 32-bit read of offset 4 differs from implied memory note size 8-bit");
        AssertValidation("I:0xX10060_0xH0004=3", L"");
        AssertValidation("I:0xX10060_0xH0004=3", L"");
        AssertValidation("I:0xX10060_0xH0008=3", L"Condition 2: No memory note for offset 8");
    }

    TEST_METHOD(TestMemoryNoteIndirectNintendoDS)
    {
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        ra::context::mocks::MockConsoleContext mockConsoleContext(DS, L"DS");
        mockGameContext.SetNote(0x12000, L"[32-bit pointer] Player data\n+0x08=[8-bit] State");

        // NDS pointers can be converted using a 24-bit read, but the memory space exceeds 24-bit
        // because of the Data TCM block, which is outside the 24-bit region to align with DSi.
        AssertValidation("I:0xW12000_0xH08=16", L"");
    }

    TEST_METHOD(TestMemoryNoteIndexedPointers)
    {
        ra::context::mocks::MockConsoleContext mockConsoleContext;
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        mockGameContext.SetNote(0x0100, L"[32-bit] Player index");
        for (unsigned int nAddress = 0x2000; nAddress < 0x2010; nAddress += 4)
            mockGameContext.SetNote(nAddress, L"[32-bit pointer] Player data\n+0x08=[8-bit] State");
        mockGameContext.SetNote(0x000C, L"[8-bit] Unrelated absolute address");

        AssertValidation("I:0xX0100*4_I:0xX2000_0xH0008=1", L"");
        AssertValidation("I:0xX0100*4_I:0xX2000_0xH000C=1", L"Condition 3: No memory note for offset 0c");
        AssertValidation("I:0xX0100*4_I:0xX2000_0xX0008=1", L"Condition 3: 32-bit read of offset 8 differs from memory note size 8-bit");
        AssertValidation("I:0xH0100*4_I:0xX2000_0xH0008=1", L"Condition 1: 8-bit read of address 0100 differs from memory note size 32-bit");
    }

    TEST_METHOD(TestMemoryNoteIndexedPointerMissingNotes)
    {
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        mockGameContext.SetNote(0x0100, L"[32-bit] Player index");

        AssertValidation("I:0xX0100*4_I:0xX2000_0xH0008=1", L"Condition 2: No memory note for address 2000");
        AssertValidation("I:0xX0104*4_I:0xX2000_0xH0008=1", L"Condition 1: No memory note for address 0104");
    }

    TEST_METHOD(TestMemoryNoteIndexedPointerMasksAndRecall)
    {
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        ra::context::mocks::MockConsoleContext mockConsoleContext(PlayStation, L"PSX");
        mockGameContext.SetNote(0x10080, L"[32-bit] Player index");
        mockGameContext.SetNote(0x12000, L"[32-bit pointer] Player data\n+0x08=[8-bit] State");

        AssertValidation("I:0xX10080*4_I:0xX12000&16777215_0xH0008=1", L"");
        AssertValidation("I:0xX10080*4_I:0xX12000&65535_0xH0008=1", L"Condition 2: Pointer mask is too small for system");
        AssertValidation("K:0xX10080_I:{recall}*4_I:0xX12000_0xH0008=1", L"");
        AssertValidation("K:4_I:{recall}_0xX12000=1", L"Condition 3: No memory note for offset 12000");
    }

    TEST_METHOD(TestRecallConstantAcrossAlts)
    {
        AssertValidation("SQ:0xX00aa4968=4_K:11160468_I:{recall}_N:0xX00000000!=0_M:0=1.3."
                         "SK:11160468_I:{recall}_N:0xX00000000!=0_R:0=1", L"");
    }

    TEST_METHOD(TestAddSourceMask)
    {
        ra::context::mocks::MockUserContext mockUserContext;
        ra::context::mocks::MockGameContext mockGameContext;
        ra::context::mocks::MockEmulatorMemoryContext mockEmulatorMemoryContext;
        ra::context::mocks::MockConsoleContext mockConsoleContext(PlayStation, L"PSX");
        mockGameContext.SetNote(0x10004, L"[8-bit] Small note");
        mockGameContext.SetNote(0x10006, L"[16-bit] Medium note");
        mockGameContext.SetNote(0x10008, L"[32-bit] Large note");
        mockGameContext.SetNote(0x1000C, L"[32-bit float] Float note");

        // PSX mask is 24-bit (0x00FFFFFF) - asking for fewer bits in an AddSource should not generate a warning
        AssertValidation("A:0xH10004&63_0=0", L"");
        AssertValidation("A:0xH10004&511_0=0", L"Condition 1: Mask is larger than 8-bit");
        AssertValidation("A:0xH10004&255_0=0", L"Condition 1: Mask returns entire 8-bit value");
        AssertValidation("A:0xL10004&63_0=0", L"Condition 1: Mask is larger than Lower4");
        AssertValidation("A:0xL10004&15_0=0", L"Condition 1: Mask returns entire Lower4 value");
        AssertValidation("A:0xN10004&3_0=0", L"Condition 1: Mask is larger than Bit1");
        AssertValidation("A:0xN10004&1_0=0", L"Condition 1: Mask returns entire Bit1 value");
        AssertValidation("A:0x 10006&511_0=0", L"");
        AssertValidation("A:0x 10006&65536_0=0", L"Condition 1: Mask is larger than 16-bit");
        AssertValidation("A:0x 10006&65535_0=0", L"Condition 1: Mask returns entire 16-bit value");
        AssertValidation("A:0xX10008&4294967294_0=0", L"");
        AssertValidation("A:0xX10008&4294967295_0=0", L"Condition 1: Mask returns entire 32-bit value");
        AssertValidation("A:fF1000C&4294967295_0=0", L""); // float values can implicitly exceed 32-bit values, so a 32-bit mask on a 32-bit float is still logically valid
    }
};

} // namespace tests
} // namespace util
} // namespace data
} // namespace ra
