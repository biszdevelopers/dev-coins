#include <gtest/gtest.h>

#include <string>

#include "infrastructure/security/Security.h"

namespace {

constexpr const char* kRfcSecret = "JBSWY3DPEHPK3PXP";
constexpr const char* kMfaKey =
    "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f";

}  // namespace

TEST(SecurityTotpTest, MatchesKnownHmacSha256Vector)
{
    dcms::infrastructure::initializeSecurity();
    EXPECT_EQ(dcms::infrastructure::totpCode(kRfcSecret, 1700000000LL),
              "049486");
}

TEST(SecurityTotpTest, VerifiesCurrentAndAdjacentSteps)
{
    dcms::infrastructure::initializeSecurity();
    const std::string code =
        dcms::infrastructure::totpCode(kRfcSecret, 1700000000LL);
    EXPECT_TRUE(dcms::infrastructure::verifyTotp(kRfcSecret, code, 1700000000LL));
    EXPECT_TRUE(dcms::infrastructure::verifyTotp(kRfcSecret, code, 1700000029LL));
    EXPECT_FALSE(dcms::infrastructure::verifyTotp(kRfcSecret, "000000",
                                                  1700000000LL));
    EXPECT_FALSE(dcms::infrastructure::verifyTotp(kRfcSecret, "12345",
                                                  1700000000LL));
}

TEST(SecurityMfaStorageTest, EncryptsAndDecryptsWithKey)
{
    dcms::infrastructure::initializeSecurity();
    const std::string secret = dcms::infrastructure::generateTotpSecret();
    const std::string encrypted =
        dcms::infrastructure::encryptMfaSecret(secret, kMfaKey);
    EXPECT_NE(encrypted, secret);
    EXPECT_EQ(dcms::infrastructure::decryptMfaSecret(encrypted, kMfaKey),
              secret);
}

TEST(SecurityPasswordTest, HashesAndVerifiesPassword)
{
    dcms::infrastructure::initializeSecurity();
    const std::string hash =
        dcms::infrastructure::hashPassword("correct horse battery staple");
    EXPECT_TRUE(dcms::infrastructure::verifyPassword(
        hash, "correct horse battery staple"));
    EXPECT_FALSE(dcms::infrastructure::verifyPassword(hash, "wrong password"));
    EXPECT_FALSE(dcms::infrastructure::verifyPassword("", "anything"));
}

TEST(SecurityEncodingTest, Base32RoundTripsAndHashesAreStable)
{
    dcms::infrastructure::initializeSecurity();
    const std::string input = "DCMS security";
    EXPECT_EQ(dcms::infrastructure::base32Decode(
                  dcms::infrastructure::base32Encode(input)),
              input);
    EXPECT_EQ(dcms::infrastructure::sha256Hex("abc"),
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST(SecurityComparisonTest, EmptyValuesNeverMatch)
{
    // An empty supplied secret must never compare equal to an empty stored one.
    EXPECT_FALSE(dcms::infrastructure::constantTimeEquals("", ""));
    EXPECT_FALSE(dcms::infrastructure::constantTimeEquals("abc", ""));
    EXPECT_FALSE(dcms::infrastructure::constantTimeEquals("", "abc"));
    EXPECT_TRUE(dcms::infrastructure::constantTimeEquals("abc", "abc"));
    EXPECT_FALSE(dcms::infrastructure::constantTimeEquals("abc", "abd"));
}
