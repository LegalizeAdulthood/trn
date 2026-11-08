/* MockEnvironment.h
 */
// This software is copyrighted as detailed in the LICENSE file.
// Copyright (c) 2026, Richard Thomson
#ifndef TEST_SUPPORT_MOCK_ENVIRONMENT_H
#define TEST_SUPPORT_MOCK_ENVIRONMENT_H

#include <gmock/gmock.h>

#include <initializer_list>
#include <list>
#include <optional>
#include <string>

namespace trn
{
namespace testing
{

struct MockEnvironment
{
    MockEnvironment();
    virtual ~MockEnvironment();

    ::testing::StrictMock<::testing::MockFunction<char *(const char *)>> getter;

    void expect_env(const char *name, const char *value);
    void expect_no_envar(const char *name);
    void expect_env_repeatedly(const char *name, const char *value);
    void expect_no_envars(std::initializer_list<const char *> envars);

private:
    struct SavedEnvironmentValue
    {
        std::string                name;
        std::optional<std::string> value;
    };

    void save_environment(const char *name);

    std::list<std::string>           m_values;
    std::list<SavedEnvironmentValue> m_saved_environment;
};

} // namespace testing
} // namespace trn

#endif
