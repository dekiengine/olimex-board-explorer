#include "map/Lz4.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace
{
/// What `packed` unpacks to in a buffer of `room`, or "" when it is damaged.
std::string Unpacked(const std::vector<uint8_t>& packed, size_t room = 64)
{
    std::string out(room, '?');
    out.resize(UnpackLz4(packed, { reinterpret_cast<uint8_t*>(out.data()), out.size() }));
    return out;
}
}  // namespace

TEST(Lz4, UnpacksPlainBytes)
{
    EXPECT_EQ(Unpacked({ 0x30, 'a', 'b', 'c' }), "abc");
}

TEST(Lz4, RepeatsWhatCameBefore)
{
    // "abcd", then four bytes from four back, then "e".
    EXPECT_EQ(Unpacked({ 0x40, 'a', 'b', 'c', 'd', 4, 0, 0x10, 'e' }), "abcdabcde");
    // One byte over and over, and two that overlap with themselves.
    EXPECT_EQ(Unpacked({ 0x12, 'a', 1, 0, 0x10, 'b' }), "aaaaaaab");
    EXPECT_EQ(Unpacked({ 0x21, 'a', 'b', 2, 0, 0x10, 'c' }), "abababac");
}

TEST(Lz4, ReadsLongLengths)
{
    // 15 and 5 more plain bytes.
    std::vector<uint8_t> packed(22, 'x');
    packed[0] = 0xF0;
    packed[1] = 5;
    EXPECT_EQ(Unpacked(packed), std::string(20, 'x'));
}

TEST(Lz4, RefusesDamagedData)
{
    // More plain bytes than there are.
    EXPECT_EQ(Unpacked({ 0x50, 'a', 'b' }), "");
    // From before the start, and from nowhere.
    EXPECT_EQ(Unpacked({ 0x10, 'a', 9, 0, 0x10, 'b' }), "");
    EXPECT_EQ(Unpacked({ 0x10, 'a', 0, 0, 0x10, 'b' }), "");
    // Half a distance.
    EXPECT_EQ(Unpacked({ 0x10, 'a', 1 }), "");
    // More than there is room for.
    EXPECT_EQ(Unpacked({ 0x30, 'a', 'b', 'c' }, 2), "");
    EXPECT_EQ(Unpacked({ 0x1F, 'a', 1, 0, 200, 0x10, 'b' }), "");
}
