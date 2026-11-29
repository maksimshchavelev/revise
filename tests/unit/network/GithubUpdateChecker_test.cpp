// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include <gtest/gtest.h>                   // for gtest
#include <network/GithubUpdateChecker.hpp> // for GithubUpdateChecker

using namespace network;

namespace {
class GithubUpdateCheckerTest : public testing::Test {
  protected:
    RequestExecutionContext context;
};
} // namespace

TEST_F(GithubUpdateCheckerTest, parse_repository_url_with_github_host) {
    const GithubUpdateChecker checker{context, u"https://github.com/maksimshchavelev/revise"};
    EXPECT_EQ(checker.api_url(), QUrl{"https://api.github.com/repos/maksimshchavelev/revise/releases/latest"});
}


TEST_F(GithubUpdateCheckerTest, parse_repository_url_with_github_host_with_trailing_slash) {
    const GithubUpdateChecker checker{context, u"https://github.com/maksimshchavelev/revise"};
    EXPECT_EQ(checker.api_url(), QUrl{"https://api.github.com/repos/maksimshchavelev/revise/releases/latest"});
}


TEST_F(GithubUpdateCheckerTest, parse_repository_url_without_github_host) {
    const GithubUpdateChecker checker{context, u"maksimshchavelev/revise"};
    EXPECT_EQ(checker.api_url(), QUrl{"https://api.github.com/repos/maksimshchavelev/revise/releases/latest"});
}
