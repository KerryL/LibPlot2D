/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  dataTests.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Tests for math and file parsing.  These do not require a window.

// Local headers
#include "plotFixture.h"
#include "testFramework.h"

// LibPlot2D headers
#include "lp2d/parser/genericFile.h"
#include "lp2d/utilities/managedList.h"
#include "lp2d/utilities/math/expressionTree.h"
#include "lp2d/utilities/signals/derivative.h"
#include "lp2d/utilities/signals/integral.h"

// Standard C++ headers
#include <cstdio>
#include <fstream>

using namespace LibPlot2D;

TEST(ExpressionsUseCurveData)
{
	ManagedList<const Dataset2D> list;
	list.Add(MakeDataset({ 0.0, 1.0, 2.0 }, { 1.0, 2.0, 5.0 }));
	list.Add(MakeDataset({ 0.0, 1.0, 2.0 }, { 10.0, 20.0, 30.0 }));

	Dataset2D result;
	ExpressionTree tree(&list);
	CHECK_TEXT(tree.Solve(_T("[1]*2+[2]"), result, 1.0), wxEmptyString);
	CHECK(result.GetNumberOfPoints() == 3);
	CHECK_NEAR(result.GetY()[2], 40.0, 1.0e-9);
	CHECK_NEAR(result.GetX()[2], 2.0, 1.0e-9);
}

TEST(InvalidExpressionsAreReported)
{
	ManagedList<const Dataset2D> list;
	list.Add(MakeDataset({ 0.0, 1.0 }, { 1.0, 2.0 }));

	Dataset2D result;
	ExpressionTree tree(&list);
	CHECK(!tree.Solve(_T("[1]+("), result, 1.0).IsEmpty());
	CHECK(!tree.Solve(_T("[7]"), result, 1.0).IsEmpty());
}

TEST(DerivativeAndIntegral)
{
	const auto data(MakeDataset({ 0.0, 1.0, 2.0, 3.0 }, { 0.0, 2.0, 4.0, 6.0 }));
	const Dataset2D derivative(DiscreteDerivative::ComputeTimeHistory(*data));
	CHECK_NEAR(derivative.GetY()[2], 2.0, 1.0e-9);

	const Dataset2D integral(DiscreteIntegral::ComputeTimeHistory(*data));
	CHECK_NEAR(integral.GetY().back(), 9.0, 1.0e-9);
}

TEST(TimeUnitsAreRecognized)
{
	double factor;
	CHECK(GuiInterface::UnitStringToFactor(_T("msec"), factor));
	CHECK_NEAR(factor, 1000.0, 0.0);
	CHECK(!GuiInterface::UnitStringToFactor(_T("bogus"), factor));
}

static wxArrayString ReadDescriptions(const std::string& header)
{
	const char* fileName("lp2dTest.csv");
	{
		std::ofstream file(fileName, std::ios::binary);
		file << header << "\r\n0,1,2\r\n1,2,3\r\n2,3,4\r\n";
	}

	GenericFile file(fileName);
	file.Initialize();
	remove(fileName);
	return file.GetAllDescriptions();
}

TEST(FileHeadersKeepSpecialCharacters)
{
	const wxString expected(wxString::FromUTF8("Temp [\xC2\xB0" "C]"));
	const std::string encodings[] = {
		"Time,Temp [\xC2\xB0" "C],B",// UTF-8
		"\xEF\xBB\xBFTime,Temp [\xC2\xB0" "C],B",// UTF-8 with byte order mark
		"Time,Temp [\xB0" "C],B" };// Latin-1

	for (const auto& header : encodings)
	{
		const wxArrayString names(ReadDescriptions(header));
		CHECK(names.size() == 3);
		if (names.size() == 3)
		{
			CHECK_TEXT(names[0], _T("Time"));
			CHECK_TEXT(names[1], expected);
		}
	}
}
