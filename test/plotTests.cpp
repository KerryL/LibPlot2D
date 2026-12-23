/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotTests.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Tests for plot appearance and for the interaction between the plot and grid.

// Local headers
#include "plotFixture.h"
#include "testFramework.h"

// Standard C++ headers
#include <algorithm>
#include <cstdio>
#include <fstream>

using namespace LibPlot2D;
using Column = PlotListGrid::Column;

static int GetShade(const wxImage& image, const int& x, const int& y)
{
	return (image.GetRed(x, y) + image.GetGreen(x, y) + image.GetBlue(x, y)) / 3;
}

/// Finds lines that cross the specified row or column of pixels.
/// \returns The first pixel and width of each line.
static std::vector<std::pair<int, int>> FindLines(const wxImage& image, const bool& vertical, const int& at)
{
	std::vector<std::pair<int, int>> lines;
	const int size(vertical ? image.GetWidth() : image.GetHeight());
	int start(-1);
	for (int i = 0; i <= size; ++i)
	{
		const bool filled(i < size && GetShade(image, vertical ? i : at, vertical ? at : i) < 250);
		if (filled && start < 0)
			start = i;
		else if (!filled && start >= 0)
		{
			lines.push_back(std::make_pair(start, i - start));
			start = -1;
		}
	}
	return lines;
}

/// Finds the center of a red curve crossing the specified row or column.
static double FindRedCurve(const wxImage& image, const bool& vertical, const int& at)
{
	double sum(0.0), weighted(0.0);
	const int size(vertical ? image.GetWidth() : image.GetHeight());
	for (int i = 0; i < size; ++i)
	{
		const int x(vertical ? i : at), y(vertical ? at : i);
		const int strength(image.GetRed(x, y) - image.GetGreen(x, y));
		if (strength <= 0)
			continue;
		sum += strength;
		weighted += strength * (i + 0.5);
	}
	return sum > 0.0 ? weighted / sum : -1.0;
}

// Checks that a curve is drawn on the gridline that has the same value
static void CheckAlignment(const double& xStart, const double& xRange, const double& yStart, const double& yRange)
{
	PlotFixture plot;
	const double x(xStart + 0.4 * xRange), y(yStart + 0.4 * yRange);
	plot.gui->AddCurve(MakeDataset({ x, x, xStart + xRange }, { yStart, y, y }), _T("step"));
	plot.renderer->SetXLimits(xStart, xStart + xRange);
	plot.renderer->SetLeftYLimits(yStart, yStart + yRange);
	plot.renderer->SetBottomMajorResolution(xRange / 5.0);
	plot.renderer->SetLeftMajorResolution(yRange / 5.0);

	plot.renderer->SetCurveProperties(0, Color::ColorRed, false, false, 1.0, 0);
	const wxImage background(plot.GetImage());
	plot.renderer->SetCurveProperties(0, Color::ColorRed, true, false, 1.0, 0);
	const wxImage image(plot.GetImage());

	// Choose a row and column between gridlines
	const auto rows(FindLines(background, false, background.GetWidth() / 2 + 7));
	const auto columns(FindLines(background, true, background.GetHeight() / 2 + 7));
	CHECK(rows.size() >= 6 && columns.size() >= 6);
	if (rows.size() < 6 || columns.size() < 6)
		return;

	// Rows are listed from the top, the curve is on the second gridline from the bottom axis
	const auto row(rows[3]);
	const auto column(columns[columns.size() - 4]);
	const int belowCurve((rows[3].first + rows[4].first) / 2);
	const int rightOfCurve((columns[columns.size() - 2].first + columns[columns.size() - 3].first) / 2);

	// The exact value is always within the gridline, so it's never more than half
	// a pixel from the center.  Allow a bit more for measurement error.
	CHECK_NEAR(FindRedCurve(image, true, belowCurve), column.first + 0.5 * column.second, 0.6);
	CHECK_NEAR(FindRedCurve(image, false, rightOfCurve), row.first + 0.5 * row.second, 0.6);
}

TEST(CurvesMatchGridlines)
{
	CheckAlignment(0.0, 10.0, 0.0, 5.0);
}

TEST(CurvesMatchGridlinesForUnixTime)
{
	CheckAlignment(1766400000.0, 3600.0, 0.0, 5.0);
	CheckAlignment(1766400000.0, 0.1, 0.0, 5.0);
}

TEST(CurvesMatchGridlinesForLargeY)
{
	CheckAlignment(0.0, 10.0, 1.0e8, 5.0);
}

TEST(GridlinesAreSharp)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 0.0, 0.001, 0.001);
	const int expectedWidth(static_cast<int>(plot.renderer->GetThinLineWidth()));
	for (int i = 0; i < 4; ++i)
	{
		plot.Resize(900 + 23 * i, 700 + 17 * i);
		plot.renderer->SetXLimits(0.0, 7.0 + 0.7 * i);
		plot.renderer->SetLeftYLimits(0.0, 5.0 + 0.3 * i);
		const wxImage image(plot.GetImage());
		for (const auto& line : FindLines(image, true, image.GetHeight() / 2 + 7))
		{
			if (line.first > 90)// Skip axis labels
				CHECK(line.second == expectedWidth);
		}
	}
}

TEST(LastLabelFitsInWindow)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 0.0, 2.0e9, 1.0);
	plot.renderer->SetXLimits(1766400000.0, 1766400000.01);
	const wxImage image(plot.GetImage());
	int marks(0);
	for (int y = image.GetHeight() / 2; y < image.GetHeight(); ++y)
	{
		for (int x = image.GetWidth() - 2; x < image.GetWidth(); ++x)
			marks += GetShade(image, x, y) < 250;
	}
	CHECK(marks == 0);
}

TEST(DrawingTwiceGivesSameImage)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 0.0, 7.3, 1.9);
	const wxImage first(plot.GetImage()), second(plot.GetImage());
	CHECK(first.GetSize() == second.GetSize() && std::equal(first.GetData(),
		first.GetData() + 3 * first.GetWidth() * first.GetHeight(), second.GetData()));
}

TEST(AddingCurvesFillsGrid)
{
	PlotFixture plot;
	plot.AddLine(_T("first"), 0.0, 0.0, 1.0, 1.0);
	plot.AddLine(_T("second"), 0.0, 1.0, 1.0, 0.0);

	CHECK(plot.gui->GetCurveCount() == 2);
	CHECK(plot.grid->GetNumberRows() == 3);
	CHECK_TEXT(plot.GetCell(0, Column::Name), _T("first"));
	CHECK_TEXT(plot.GetCell(1, Column::Name), _T("second"));
	CHECK_TEXT(plot.GetCell(1, Column::LineSize), _T("1"));
	CHECK_TEXT(plot.GetCell(1, Column::MarkerSize), _T("-1"));
	CHECK_TEXT(plot.GetCell(1, Column::Visible), _T("1"));
	CHECK(plot.gui->CurveIsVisible(1));
	CHECK(!plot.gui->CurveIsOnRightAxis(1));
	CHECK(plot.grid->GetCellBackgroundColour(1, static_cast<int>(Column::Color))
		!= plot.grid->GetCellBackgroundColour(2, static_cast<int>(Column::Color)));
}

TEST(RemovingCurvesKeepsOrder)
{
	PlotFixture plot;
	for (int i = 0; i < 5; ++i)
		plot.AddLine(wxString::Format(_T("c%i"), i), 0.0, i, 1.0, i);

	wxArrayInt rows;
	rows.Add(2);
	rows.Add(4);
	plot.gui->RemoveCurves(rows);
	CHECK(plot.gui->GetCurveCount() == 3);
	CHECK_TEXT(plot.GetCell(0, Column::Name), _T("c0"));
	CHECK_TEXT(plot.GetCell(1, Column::Name), _T("c2"));
	CHECK_TEXT(plot.GetCell(2, Column::Name), _T("c4"));

	plot.gui->ClearAllCurves();
	CHECK(plot.gui->GetCurveCount() == 0);
	CHECK(plot.grid->GetNumberRows() == 0);
	plot.GetImage();

	plot.AddLine(_T("again"), 0.0, 0.0, 1.0, 1.0);
	CHECK(plot.grid->GetNumberRows() == 2);
}

TEST(AddingManyCurvesRendersOnce)
{
	PlotFixture plot;
	plot.GetImage();
	plot.ProcessEvents();
	plot.renderCount = 0;
	{
		GuiInterface::ScopedUpdate update(*plot.gui);
		for (int i = 0; i < 20; ++i)
			plot.AddLine(_T("curve"), 0.0, i, 1.0, i + 1);
	}
	plot.ProcessEvents();
	CHECK_NEAR(plot.renderCount, 1, 0);
}

static Color GetGridColor(const PlotFixture& plot, const unsigned int& curve)
{
	return Color(plot.grid->GetCellBackgroundColour(curve + 1, static_cast<int>(Column::Color)));
}

TEST(EditsInGridChangePlot)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	const Color color(GetGridColor(plot, 0));

	const int thin(CountPixels(plot.GetImage(), color));
	CHECK(thin > 100);

	plot.EditCell(0, Column::LineSize, _T("4"));
	CHECK(CountPixels(plot.GetImage(), color) > 2 * thin);

	plot.ClickCell(0, Column::Visible);
	CHECK(!plot.gui->CurveIsVisible(0));
	CHECK(plot.gui->CurveIsVisible(1));
	CHECK(CountPixels(plot.GetImage(), color) == 0);

	plot.ClickCell(0, Column::Visible);
	CHECK(plot.gui->CurveIsVisible(0));
	CHECK(CountPixels(plot.GetImage(), color) > 2 * thin);

	plot.ClickCell(0, Column::RightAxis);
	CHECK(plot.gui->CurveIsOnRightAxis(0));
	CHECK(!plot.gui->CurveIsOnRightAxis(1));
}

static int CountDifferences(const wxImage& a, const wxImage& b)
{
	if (a.GetSize() != b.GetSize())
		return -1;

	int count(0);
	for (int y = 0; y < a.GetHeight(); ++y)
	{
		for (int x = 0; x < a.GetWidth(); ++x)
		{
			if (a.GetRed(x, y) != b.GetRed(x, y) ||
				a.GetGreen(x, y) != b.GetGreen(x, y) ||
				a.GetBlue(x, y) != b.GetBlue(x, y))
				++count;
		}
	}
	return count;
}

TEST(RightAxisIsCorrectInFirstRepaint)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 200.0);
	const wxImage original(plot.GetImage());

	// Compare what is displayed after a single update to what further updates display
	const auto check([&plot]()
	{
		plot.ProcessEvents();
		const wxImage first(plot.renderer->GetImage());
		CHECK_NEAR(CountDifferences(first, plot.GetImage()), 0, 0);
		return first;
	});

	plot.ClickCell(1, Column::RightAxis);
	CHECK(CountDifferences(check(), original) > 100);

	// Hiding or showing the only curve on the right axis also changes the axis
	plot.ClickCell(1, Column::Visible);
	check();
	plot.ClickCell(1, Column::Visible);
	check();

	plot.ClickCell(1, Column::RightAxis);
	CHECK_NEAR(CountDifferences(check(), original), 0, 0);

	plot.ClickCell(1, Column::RightAxis);
	check();
	plot.gui->RemoveCurve(1);
	check();
}

TEST(HideAllCurvesWithGrid)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	const Color color(GetGridColor(plot, 1));
	plot.gui->HideAllCurves();
	CHECK(!plot.gui->CurveIsVisible(0) && !plot.gui->CurveIsVisible(1));
	CHECK(CountPixels(plot.GetImage(), color) == 0);
}

TEST(LegendListsVisibleCurves)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	plot.renderer->SetXLimits(5.0, 6.0);// Move the curves out of view, so only the legend is left
	const Color first(GetGridColor(plot, 0)), second(GetGridColor(plot, 1));
	CHECK(CountPixels(plot.GetImage(), first) == 0);

	plot.renderer->SetLegendOn();
	wxImage image(plot.GetImage());
	CHECK(CountPixels(image, first) > 5);
	CHECK(CountPixels(image, second) > 5);

	plot.ClickCell(0, Column::Visible);
	image = plot.GetImage();
	CHECK(CountPixels(image, first) == 0);
	CHECK(CountPixels(image, second) > 5);
}

TEST(RenamingCurveChangesLegend)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.renderer->SetXLimits(5.0, 6.0);
	plot.renderer->SetLegendOn();
	const int before(CountPixels(plot.GetImage(), Color::ColorBlack));
	plot.EditCell(0, Column::Name, _T("a much longer name for this curve"));
	CHECK(CountPixels(plot.GetImage(), Color::ColorBlack) > before + 50);
}

TEST(CursorValuesAreShown)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 0.0, 10.0, 20.0);
	plot.gui->UpdateCursorValues(true, true, 2.0, 5.0);
	double left(0.0), right(0.0), difference(0.0);
	plot.GetCell(0, Column::LeftCursor).ToDouble(&left);
	plot.GetCell(0, Column::RightCursor).ToDouble(&right);
	plot.GetCell(0, Column::Difference).ToDouble(&difference);
	CHECK_NEAR(left, 4.0, 1.0e-6);
	CHECK_NEAR(right, 10.0, 1.0e-6);
	CHECK_NEAR(difference, 6.0, 1.0e-6);

	plot.gui->UpdateCursorValues(false, false, 2.0, 5.0);
	CHECK_TEXT(plot.GetCell(0, Column::LeftCursor), wxEmptyString);
	CHECK_TEXT(plot.GetCell(0, Column::Difference), wxEmptyString);
}

static std::unique_ptr<Dataset2D> MakeSine()
{
	std::vector<double> x, y;
	for (int i = 0; i < 1024; ++i)
	{
		x.push_back(0.01 * i);
		y.push_back(sin(10.0 * x.back()));
	}
	return MakeDataset(x, y);
}

TEST(DataOperationsAddNamedCurves)
{
	PlotFixture plot;
	plot.gui->AddCurve(MakeSine(), _T("s"));
	const wxArrayInt rows(PlotFixture::Rows(0));

	plot.gui->PlotDerivative(rows);
	CHECK_TEXT(plot.GetCell(1, Column::Name), _T("d/dt(s)"));
	plot.gui->PlotIntegral(rows);
	CHECK_TEXT(plot.GetCell(2, Column::Name), _T("integral(s)"));
	plot.gui->PlotRMS(rows);
	CHECK_TEXT(plot.GetCell(3, Column::Name), _T("RMS(s)"));
	plot.gui->AddCurve(_T("[1]*2"));
	CHECK_TEXT(plot.GetCell(4, Column::Name), _T("[1]*2"));

	DialogAnswers::text = _T("3");
	plot.gui->BitMask(rows);
	CHECK_TEXT(plot.GetCell(5, Column::Name), _T("s, Bit 3"));
	plot.gui->TimeShift(rows);
	CHECK_TEXT(plot.GetCell(6, Column::Name), _T("s, t = t0 + 3"));
	plot.gui->ScaleXData(rows);
	CHECK(plot.GetCell(7, Column::Name).StartsWith(_T("s, X-scaled by 3")));
	plot.gui->FitCurves(rows);
	CHECK(plot.GetCell(8, Column::Name).StartsWith(_T("Fit [1] (R^2")));
	CHECK(plot.gui->GetCurveCount() == 9);
	CHECK(DialogAnswers::messages.IsEmpty());
}

TEST(ScalingAllCurvesKeepsStyles)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	plot.EditCell(1, Column::LineSize, _T("3"));
	plot.ClickCell(1, Column::RightAxis);
	plot.ClickCell(0, Column::Visible);
	const wxColour color(GetGridColor(plot, 1).ToWxColor());

	wxArrayInt timeRow;
	timeRow.Add(0);
	DialogAnswers::text = _T("2");
	plot.gui->ScaleXData(timeRow);
	CHECK(plot.gui->GetCurveCount() == 2);
	CHECK_TEXT(plot.GetCell(1, Column::Name), _T("b"));
	CHECK_TEXT(plot.GetCell(1, Column::LineSize), _T("3"));
	CHECK(GetGridColor(plot, 1).ToWxColor() == color);
	CHECK(!plot.gui->CurveIsVisible(0) && plot.gui->CurveIsVisible(1));
	CHECK(!plot.gui->CurveIsOnRightAxis(0) && plot.gui->CurveIsOnRightAxis(1));
}

TEST(FrequencyCurvesChangeXLabel)
{
	PlotFixture plot;
	plot.gui->AddCurve(MakeSine(), _T("s"));
	plot.gui->SetTimeUnits(_T("sec"));
	CHECK_TEXT(plot.renderer->GetXLabel(), _T("Time [sec]"));

	DialogAnswers::acceptOthers = true;
	plot.gui->PlotFFT(PlotFixture::Rows(0));
	CHECK(plot.gui->GetCurveCount() == 2);
	CHECK_TEXT(plot.GetCell(1, Column::Name), _T("FFT(s)"));
	CHECK_TEXT(plot.GetCell(1, Column::MarkerSize), _T("0"));

	plot.ClickCell(0, Column::Visible);
	CHECK_TEXT(plot.renderer->GetXLabel(), _T("Frequency [Hz]"));
	plot.ClickCell(0, Column::Visible);
	CHECK_TEXT(plot.renderer->GetXLabel(), _T("Time [sec]"));
}

TEST(FilesLoadAndExport)
{
	const char* inputFile("lp2dInput.csv");
	const char* outputFile("lp2dOutput.csv");
	{
		std::ofstream file(inputFile);
		file << "Time [msec],Speed\n0,1\n1,2\n2,4\n";
	}

	PlotFixture plot;
	plot.gui->RegisterAllBuiltInFileTypes();
	const wxString inputName(inputFile);
	CHECK(plot.gui->LoadFiles(wxArrayString(1, &inputName)));
	CHECK(plot.gui->GetCurveCount() == 1);
	CHECK_TEXT(plot.GetCell(0, Column::Name), _T("Speed"));
	CHECK_TEXT(plot.renderer->GetXLabel(), _T("Time [msec]"));

	plot.gui->ReloadData();
	CHECK(plot.gui->GetCurveCount() == 1);
	remove(inputFile);

	plot.AddLine(wxString::FromUTF8("\xCE\xA9"), 0.0, 5.0, 1.0, 6.0);
	plot.EditCell(0, Column::Name, _T("Renamed"));
	remove(outputFile);
	DialogAnswers::fileName = outputFile;
	plot.gui->ExportData();

	std::ifstream file(outputFile);
	std::string header, firstRow;
	std::getline(file, header);
	std::getline(file, firstRow);
	CHECK_TEXT(wxString::FromUTF8(header.c_str()),
		wxString::FromUTF8("Time [msec],Renamed,Time [msec],\xCE\xA9"));
	CHECK_TEXT(firstRow, _T("0,1,0,5"));
	file.close();
	remove(outputFile);
}

TEST(PastedTextIsLoaded)
{
	PlotFixture plot;
	plot.gui->RegisterAllBuiltInFileTypes();
	CHECK(plot.gui->LoadText(_T("Time [sec],Speed\n0,1\n1,2\n2,4\n")));
	CHECK(plot.gui->GetCurveCount() == 1);
	CHECK_TEXT(plot.GetCell(0, Column::Name), _T("Speed"));
	CHECK(DialogAnswers::messages.IsEmpty());
}

TEST(PlotWorksWithoutGrid)
{
	PlotFixture plot(false);
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	plot.renderer->SetCurveProperties(0, Color::ColorRed, true, false, 2.0, -1);
	plot.renderer->SetCurveProperties(1, Color::ColorBlue, true, false, 2.0, -1);

	wxImage image(plot.GetImage());
	CHECK(CountPixels(image, Color::ColorRed) > 100);
	CHECK(CountPixels(image, Color::ColorBlue) > 100);

	plot.gui->RemoveCurve(0);
	image = plot.GetImage();
	CHECK(CountPixels(image, Color::ColorRed) == 0);
	CHECK(CountPixels(image, Color::ColorBlue) > 100);

	plot.gui->SetXDataLabel(_T("Frequency"));
	CHECK_TEXT(plot.renderer->GetXLabel(), _T("Frequency"));
	plot.gui->ClearAllCurves();
	CHECK(plot.gui->GetCurveCount() == 0);
}

TEST(StylesWorkWithoutGrid)
{
	PlotFixture plot(false);
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	const Color first(PlotModel::GetDefaultColor(0)), second(PlotModel::GetDefaultColor(1));

	wxImage image(plot.GetImage());
	CHECK(CountPixels(image, first) > 100);
	CHECK(CountPixels(image, second) > 5);// Sloped lines have few pixels with the exact color

	plot.renderer->SetCurveProperties(1, Color::ColorBlue, true, true, 2.0, -1);
	CHECK(plot.gui->CurveIsVisible(1) && plot.gui->CurveIsOnRightAxis(1));
	CHECK(!plot.gui->CurveIsOnRightAxis(0));

	plot.gui->HideAllCurves();
	CHECK(!plot.gui->CurveIsVisible(0) && !plot.gui->CurveIsVisible(1));
	image = plot.GetImage();
	CHECK(CountPixels(image, first) == 0);
	CHECK(CountPixels(image, Color::ColorBlue) == 0);
}

TEST(LegendWorksWithoutGrid)
{
	PlotFixture plot(false);
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.renderer->SetXLimits(5.0, 6.0);
	CHECK(!plot.renderer->LegendIsVisible());
	CHECK(CountPixels(plot.GetImage(), PlotModel::GetDefaultColor(0)) == 0);

	plot.renderer->SetLegendOn();
	CHECK(CountPixels(plot.GetImage(), PlotModel::GetDefaultColor(0)) > 5);
}

TEST(OperationsWorkWithoutGrid)
{
	PlotFixture plot(false);
	plot.gui->AddCurve(MakeSine(), _T("s"));
	plot.gui->PlotDerivative(PlotFixture::Rows(0));
	CHECK(plot.gui->GetCurveCount() == 2);
	CHECK_TEXT(plot.gui->GetModel().GetName(1), _T("d/dt(s)"));
	plot.gui->RemoveSelectedCurves();
	CHECK(plot.gui->GetCurveCount() == 2);
}

TEST(ChangesToRendererUpdateGrid)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.renderer->SetCurveProperties(0, Color::ColorBlue, true, true, 2.5, 3);
	CHECK(GetGridColor(plot, 0).ToWxColor() == Color::ColorBlue.ToWxColor());
	CHECK_TEXT(plot.GetCell(0, Column::LineSize), _T("2.5"));
	CHECK_TEXT(plot.GetCell(0, Column::MarkerSize), _T("3"));
	CHECK_TEXT(plot.GetCell(0, Column::RightAxis), _T("1"));
}

TEST(InvalidNumbersInGridAreReplaced)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.EditCell(0, Column::LineSize, _T("3.0"));
	CHECK_TEXT(plot.GetCell(0, Column::LineSize), _T("3.0"));
	plot.EditCell(0, Column::LineSize, wxEmptyString);
	CHECK_TEXT(plot.GetCell(0, Column::LineSize), _T("3"));
	CHECK_NEAR(plot.gui->GetModel().GetStyle(0).lineSize, 3.0, 0.0);
}

TEST(RemovingAllRowsIncludingTime)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.AddLine(_T("b"), 0.0, 0.0, 1.0, 2.0);
	plot.grid->SelectAll();
	plot.gui->RemoveSelectedCurves();
	CHECK(plot.gui->GetCurveCount() == 0);
	CHECK(plot.grid->GetNumberRows() == 0);
}

TEST(FrequencyResponseHasNoMarkers)
{
	PlotFixture plot;
	plot.gui->SetTimeUnits(_T("sec"));
	plot.gui->AddCurve(MakeSine(), _T("in"));
	plot.gui->AddCurve(MakeSine(), _T("out"));
	DialogAnswers::acceptOthers = true;
	plot.gui->GenerateFRF();
	CHECK(plot.gui->GetCurveCount() > 2);
	CHECK_TEXT(plot.GetCell(0, Column::MarkerSize), _T("-1"));
	CHECK_TEXT(plot.GetCell(1, Column::MarkerSize), _T("-1"));
	for (unsigned int i = 2; i < plot.gui->GetCurveCount(); ++i)
		CHECK_TEXT(plot.GetCell(i, Column::MarkerSize), _T("0"));
}

TEST(CursorValuesFollowPlot)
{
	PlotFixture plot;
	int events(0);
	plot.renderer->Bind(CURSORS_UPDATED_EVENT, [&events](wxCommandEvent& event) { ++events; event.Skip(); });
	{
		GuiInterface::ScopedUpdate update(*plot.gui);
		plot.AddLine(_T("a"), 0.0, 0.0, 10.0, 20.0);
		plot.AddLine(_T("b"), 0.0, 0.0, 10.0, 20.0);
		CHECK(events == 0);
	}
	CHECK_NEAR(events, 1, 0);
}

// Programs usually make the interface a member of the main window, so it's
// destroyed before the plot and grid
TEST(InterfaceCanBeDestroyedFirst)
{
	PlotFixture plot;
	plot.AddLine(_T("a"), 0.0, 1.0, 1.0, 1.0);
	plot.gui.reset();
	plot.grid->Refresh();
}
