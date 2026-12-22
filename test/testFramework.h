/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  testFramework.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Minimal framework for defining and running tests.

#ifndef TEST_FRAMEWORK_H_
#define TEST_FRAMEWORK_H_

// Standard C++ headers
#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

/// Holds the list of tests and the results of the test that is running.
class TestRegistry
{
public:
	static TestRegistry& Get()
	{
		static TestRegistry registry;
		return registry;
	}

	int Add(const std::string& name, std::function<void()> test)
	{
		mTests.push_back(std::make_pair(name, test));
		return 0;
	}

	void Fail(const std::string& message, const char* file, const int& line)
	{
		++mFailuresInTest;
		std::cout << "    " << file << ":" << line << ": " << message << std::endl;
	}

	/// Runs all tests with names that contain the filter.
	/// \returns The number of failed tests.
	int Run(const std::string& filter)
	{
		int failed(0), count(0);
		for (const auto& test : mTests)
		{
			if (test.first.find(filter) == std::string::npos)
				continue;

			++count;
			mFailuresInTest = 0;
			try
			{
				test.second();
			}
			catch (const std::exception& ex)
			{
				Fail(std::string("exception: ") + ex.what(), "test", 0);
			}
			catch (...)
			{
				Fail("unknown exception", "test", 0);
			}

			std::cout << (mFailuresInTest == 0 ? "ok      " : "FAILED  ") << test.first << std::endl;
			if (mFailuresInTest > 0)
				++failed;
		}

		std::cout << count - failed << " of " << count << " tests passed" << std::endl;
		return count == 0 ? 1 : failed;
	}

private:
	std::vector<std::pair<std::string, std::function<void()>>> mTests;
	int mFailuresInTest = 0;
};

#define TEST(name) \
	static void name(); \
	static const int name##Registered(TestRegistry::Get().Add(#name, name)); \
	static void name()

#define CHECK(condition) \
	do { if (!(condition)) TestRegistry::Get().Fail("expected " #condition, __FILE__, __LINE__); } while (false)

#define CHECK_NEAR(actual, expected, tolerance) \
	do { \
		const double actualValue(actual), expectedValue(expected); \
		if (!(std::fabs(actualValue - expectedValue) <= tolerance)) \
			TestRegistry::Get().Fail(#actual " is " + std::to_string(actualValue) \
				+ ", expected " + std::to_string(expectedValue), __FILE__, __LINE__); \
	} while (false)

#define CHECK_TEXT(actual, expected) \
	do { \
		const wxString actualValue(actual), expectedValue(expected); \
		if (actualValue != expectedValue) \
			TestRegistry::Get().Fail(std::string(#actual " is '") + actualValue.utf8_str().data() \
				+ "', expected '" + expectedValue.utf8_str().data() + "'", __FILE__, __LINE__); \
	} while (false)

#endif// TEST_FRAMEWORK_H_
