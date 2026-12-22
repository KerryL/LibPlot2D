/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  operationTests.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Tests for curve operations and file loading.  These do not require a window.

// Local headers
#include "plotFixture.h"
#include "testFramework.h"

// LibPlot2D headers
#include "lp2d/model/plotModel.h"
#include "lp2d/parser/fileLoader.h"
#include "lp2d/utilities/signals/curveOperations.h"

// Standard C++ headers
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <random>

using namespace LibPlot2D;

static const double pi(3.14159265358979);

/// Creates a sine wave sampled at 100 Hz.
static std::unique_ptr<Dataset2D> MakeWave(const double& frequency, const double& amplitude,
	const double& unitsPerSecond)
{
	std::vector<double> x, y;
	for (int i = 0; i < 2048; ++i)
	{
		const double time(0.01 * i);
		x.push_back(time * unitsPerSecond);
		y.push_back(amplitude * sin(2.0 * pi * frequency * time));
	}
	return MakeDataset(x, y);
}

TEST(SimpleOperations)
{
	const auto data(MakeDataset({ 0.0, 1.0, 2.0, 3.0 }, { 1.0, 3.0, 5.0, 7.0 }));

	CHECK_NEAR(CurveOperations::Derivative(*data)->GetY()[2], 2.0, 1.0e-9);
	CHECK_NEAR(CurveOperations::Integral(*data)->GetY().back(), 12.0, 1.0e-9);
	CHECK_NEAR(CurveOperations::BitMask(*data, 1)->GetY()[0], 0.0, 0.0);// 1 = 0b001
	CHECK_NEAR(CurveOperations::BitMask(*data, 1)->GetY()[1], 1.0, 0.0);// 3 = 0b011
	CHECK_NEAR(CurveOperations::TimeShift(*data, 0.5)->GetX()[1], 1.5, 1.0e-12);
	CHECK_NEAR(CurveOperations::ScaleX(*data, 10.0)->GetX()[3], 30.0, 1.0e-12);
	CHECK_NEAR(CurveOperations::RMS(*MakeDataset({ 0.0, 1.0, 2.0 }, { 4.0, 4.0, 4.0 }))->GetY().back(), 4.0, 1.0e-9);

	// The original is not modified
	CHECK_NEAR(data->GetX()[3], 3.0, 0.0);
	CHECK_NEAR(data->GetY()[3], 7.0, 0.0);
}

TEST(UnwrapRemovesJumps)
{
	const auto data(MakeDataset({ 0.0, 1.0, 2.0, 3.0 }, { 8.0, 9.0, 0.0, 1.0 }));
	const auto unwrapped(CurveOperations::Unwrap(*data, 10.0));
	for (unsigned int i = 1; i < 4; ++i)
		CHECK(unwrapped->GetY()[i] > unwrapped->GetY()[i - 1]);
}

TEST(CropIncludesStartOnly)
{
	const auto data(MakeDataset({ 0.0, 1.0, 2.0, 3.0 }, { 5.0, 6.0, 7.0, 8.0 }));
	const auto cropped(CurveOperations::CropX(*data, 1.0, 3.0));
	CHECK(cropped->GetNumberOfPoints() == 2);
	CHECK_NEAR(cropped->GetX()[0], 1.0, 0.0);
	CHECK_NEAR(cropped->GetY()[1], 7.0, 0.0);
	CHECK(CurveOperations::CropX(*data, 10.0, 20.0)->GetNumberOfPoints() == 0);
}

TEST(FFTPeakIsAtCorrectFrequency)
{
	for (const auto& unitsPerSecond : { 1.0, 1000.0 })
	{
		const auto fft(CurveOperations::FFT(*MakeWave(12.5, 3.0, unitsPerSecond),
			CurveOperations::FFTOptions(), unitsPerSecond));
		const auto peak(std::max_element(fft->GetY().begin(), fft->GetY().end()) - fft->GetY().begin());
		CHECK_NEAR(fft->GetX()[peak], 12.5, 0.05);
		CHECK_NEAR(fft->GetY()[peak], 3.0, 0.1);
	}
}

/// Creates random data sampled at 100 Hz.
static std::vector<double> MakeNoise(const unsigned int& count, const unsigned int& seed)
{
	std::mt19937 generator(seed);
	std::vector<double> y(count);
	for (auto& value : y)
		value = static_cast<double>(generator()) / 4294967296.0 - 0.5;
	return y;
}

static std::unique_ptr<Dataset2D> MakeSampled(const std::vector<double>& y)
{
	std::vector<double> x;
	for (unsigned int i = 0; i < y.size(); ++i)
		x.push_back(0.01 * i);
	return MakeDataset(x, y);
}

TEST(FRFAmplitudeIsGain)
{
	CurveOperations::FRFOptions options;
	options.computePhase = true;
	for (const auto& gain : { 0.5, 1.0, 2.0 })
	{
		const auto response(CurveOperations::FRF(*MakeWave(12.5, 3.0, 1000.0),
			*MakeWave(12.5, 3.0 * gain, 1000.0), options, 1000.0));
		CHECK(response.phase && !response.coherence);

		const auto& x(response.amplitude->GetX());
		const auto at(std::lower_bound(x.begin(), x.end(), 12.49) - x.begin());
		CHECK_NEAR(x[at], 12.5, 1.0e-6);
		CHECK_NEAR(response.amplitude->GetY()[at], 20.0 * log10(gain), 1.0e-6);
		CHECK_NEAR(response.phase->GetY()[at], 0.0, 1.0e-6);
	}
}

TEST(FRFDoesNotDependOnLengthOrOffset)
{
	for (const auto& count : { 1024, 5000, 16384 })
	{
		for (const auto& averages : { 1, 4, 7 })
		{
			auto input(MakeNoise(count, 1));
			for (auto& y : input)
				y += 10.0;
			auto output(input);
			for (auto& y : output)
				y *= 0.1;

			CurveOperations::FRFOptions options;
			options.averages = averages;
			options.computeCoherence = true;
			const auto response(CurveOperations::FRF(*MakeSampled(input), *MakeSampled(output), options, 1.0));
			for (const auto& y : response.amplitude->GetY())
				CHECK_NEAR(y, -20.0, 1.0e-6);
			for (const auto& y : response.coherence->GetY())
				CHECK_NEAR(y, 1.0, 1.0e-6);
			CHECK_NEAR(response.amplitude->GetX().back(), 50.0, 1.0e-6);// Half of the sample rate
			CHECK(response.coherence->GetX() == response.amplitude->GetX());
		}
	}
}

TEST(FRFMatchesKnownSystem)
{
	// Average of two samples:  the gain is cos(pi * f / rate), and the phase is -pi * f / rate
	const auto input(MakeNoise(32768, 2));
	auto output(input);
	for (unsigned int i = 1; i < input.size(); ++i)
		output[i] = 0.5 * (input[i] + input[i - 1]);

	CurveOperations::FRFOptions options;
	options.averages = 16;
	options.computePhase = true;
	const auto response(CurveOperations::FRF(*MakeSampled(input), *MakeSampled(output), options, 1.0));
	for (const auto& frequency : { 5.0, 20.0, 35.0 })
	{
		const auto& x(response.amplitude->GetX());
		const auto at(std::lower_bound(x.begin(), x.end(), frequency) - x.begin());
		CHECK_NEAR(response.amplitude->GetY()[at], 20.0 * log10(cos(pi * x[at] / 100.0)), 0.1);
		CHECK_NEAR(response.phase->GetY()[at], -180.0 * x[at] / 100.0, 1.0);
	}
}

TEST(CoherenceIsLowForUnrelatedSignals)
{
	CurveOperations::FRFOptions options;
	options.averages = 16;
	options.computeCoherence = true;
	const auto response(CurveOperations::FRF(*MakeSampled(MakeNoise(32768, 3)),
		*MakeSampled(MakeNoise(32768, 4)), options, 1.0));

	double sum(0.0);
	for (const auto& y : response.coherence->GetY())
	{
		CHECK(y >= 0.0 && y <= 1.0 + 1.0e-9);
		sum += y;
	}
	CHECK(sum / response.coherence->GetNumberOfPoints() < 0.15);// Expected value is 1 / averages
}

TEST(LowPassFilterRemovesHighFrequency)
{
	// 1 Hz first order filter
	const std::string numerator("6.2832"), denominator("s+6.2832");
	const auto high(CurveOperations::ApplyFilter(*MakeWave(20.0, 1.0, 1000.0), numerator, denominator, false, 1000.0));
	const auto low(CurveOperations::ApplyFilter(*MakeWave(0.1, 1.0, 1000.0), numerator, denominator, false, 1000.0));
	const auto middle(high->GetY().begin() + 1000);
	CHECK(*std::max_element(middle, high->GetY().end()) < 0.1);
	CHECK(*std::max_element(low->GetY().begin(), low->GetY().end()) > 0.95);

	// Filtering in both directions doesn't delay the signal
	const auto phaseless(CurveOperations::ApplyFilter(*MakeWave(0.5, 1.0, 1000.0), numerator, denominator, true, 1000.0));
	CHECK_NEAR(phaseless->GetY()[1000], 0.0, 0.02);
	const auto delayed(CurveOperations::ApplyFilter(*MakeWave(0.5, 1.0, 1000.0), numerator, denominator, false, 1000.0));
	CHECK(fabs(delayed->GetY()[1000]) > 0.2);
}

TEST(FitDescribesPolynomial)
{
	const auto data(MakeDataset({ 0.0, 1.0, 2.0, 3.0 }, { 1.0, 0.0, 3.0, 10.0 }));// 2x^2 - 3x + 1
	CurveFit::PolynomialFit fit;
	const auto result(CurveOperations::Fit(*data, 2, fit));
	CHECK_NEAR(result->GetY()[3], 10.0, 1.0e-6);
	CHECK_NEAR(fit.coefficients[2], 2.0, 1.0e-6);
	CHECK_NEAR(fit.rSquared, 1.0, 1.0e-6);
	CHECK_TEXT(CurveOperations::GetFitName(fit, 4), wxString::Format("Fit [4] (R^2 = 1.00): %1.2e - %0.2ex + %0.2ex^2", 1.0, 3.0, 2.0));
}

class TextFile
{
public:
	TextFile(const char* name, const std::string& contents) : mName(name)
	{
		std::ofstream file(name, std::ios::binary);
		file << contents;
	}
	~TextFile() { remove(mName); }

private:
	const char* mName;
};

static void SelectAll(DataFile& file, DataFile::SelectionData& selection)
{
	selection.selections.Clear();
	for (unsigned int i = 1; i < file.GetAllDescriptions().Count(); ++i)
		selection.selections.Add(i - 1);
}

/// Loads the specified columns from a file with the specified contents.
static bool LoadText(const std::string& text, const wxArrayInt& columns, FileLoader::Contents& contents)
{
	DialogAnswers::Reset();
	const TextFile file("lp2dA.csv", text);
	FileLoader loader([&columns](DataFile&, DataFile::SelectionData& selection)
	{
		selection.selections = columns;
	});
	loader.RegisterAllBuiltInFileTypes();
	const wxString name(_T("lp2dA.csv"));
	contents = FileLoader::Contents();
	return loader.Load(wxArrayString(1, &name), false, contents);
}

static wxArrayInt MakeList(const std::vector<int>& values)
{
	wxArrayInt list;
	for (const auto& value : values)
		list.Add(value);
	return list;
}

TEST(LoaderReadsUnusualNumbers)
{
	FileLoader::Contents contents;
	CHECK(LoadText("Time,A,B\r\n\"0\", 1,'2'\r\n1,+3,-4e-3\r\n2,,5,0x10\r\n3,.5,6.", MakeList({ 0, 1 }), contents));
	CHECK(contents.curves.size() == 2);
	if (contents.curves.size() == 2)
	{
		CHECK(contents.curves[0].data->GetX() == std::vector<double>({ 0.0, 1.0, 2.0, 3.0 }));
		CHECK(contents.curves[0].data->GetY() == std::vector<double>({ 1.0, 3.0, 5.0, 0.5 }));
		CHECK(contents.curves[1].data->GetY() == std::vector<double>({ 2.0, -4.0e-3, 16.0, 6.0 }));
	}
	CHECK(DialogAnswers::messages.IsEmpty());
}

TEST(LoaderSkipsTextColumns)
{
	const std::string text("Time,Note,A,B\n0,x,1,2\n1,y,3,4\n");
	FileLoader::Contents contents;
	CHECK(LoadText(text, MakeList({ 0 }), contents));
	CHECK_TEXT(contents.curves[0].name, _T("A"));
	CHECK(contents.curves[0].data->GetY() == std::vector<double>({ 1.0, 3.0 }));

	CHECK(LoadText(text, MakeList({ 1 }), contents));
	CHECK_TEXT(contents.curves[0].name, _T("B"));
	CHECK(contents.curves[0].data->GetY() == std::vector<double>({ 2.0, 4.0 }));
}

TEST(LoaderStopsAtIncompleteRow)
{
	// The second row has enough numbers, but not in the selected column
	FileLoader::Contents contents;
	CHECK(LoadText("Time,A,B,C,D\n0,1,2,3,4\n1,1,2,3\n2,1,2,3,4\n", MakeList({ 0, 3 }), contents));
	CHECK(DialogAnswers::messages.Count() == 1);
	CHECK(contents.curves[0].data->GetNumberOfPoints() == 1);
	CHECK(contents.curves[1].data->GetY() == std::vector<double>({ 4.0 }));
}

/// Loads the specified text using a custom format with channels "One" (scale = 2) and "Two" (scale = 10).
static bool LoadCustom(const std::string& attributes, const std::string& text,
	const wxArrayInt& columns, FileLoader::Contents& contents)
{
	const TextFile format("CustomFormats.xml", "<?xml version=\"1.0\"?><CUSTOM_FORMATS VERSION=\"1\">"
		"<FORMAT NAME=\"Test\" DELIMITER=\",\" " + attributes + "><IDENTIFIER LOCATION=\"BOF\">A,</IDENTIFIER>"
		"<CHANNEL COLUMN=\"1\" NAME=\"One\" SCALE=\"2\"/><CHANNEL COLUMN=\"2\" NAME=\"Two\" SCALE=\"10\"/>"
		"</FORMAT></CUSTOM_FORMATS>");
	return LoadText(text, columns, contents);
}

static void CheckCurve(const FileLoader::Contents& contents, const unsigned int& index,
	const wxString& name, const std::vector<double>& x, const std::vector<double>& y)
{
	CHECK(index < contents.curves.size());
	if (index >= contents.curves.size())
		return;

	CHECK_TEXT(contents.curves[index].name, name);
	CHECK(contents.curves[index].data->GetX() == x);
	CHECK(contents.curves[index].data->GetY() == y);
}

TEST(CustomFormatScales)
{
	if (wxFileExists(_T("CustomFormats.xml")))
		return;// Don't replace the user's file

	struct Example
	{
		std::string attributes;
		std::string first;// First two times
		std::string second;
	};

	// Results must be the same for all types of formats
	for (const auto& example : { Example{ "", "0", "1" }, Example{ "TIME_FORMAT=\"M:S\" ", "0:05", "0:06" },
		Example{ "ASYNC=\"TRUE\" ", "0", "1" }, Example{ "ASYNC=\"TRUE\" TIME_FORMAT=\"M:S\" ", "0:05", "0:06" } })
	{
		const std::vector<double> x({ 0.0, 1.0 });
		const std::string text("A,B,C\n" + example.first + ",1,2\n" + example.second + ",3,4\n");
		FileLoader::Contents contents;
		CHECK(LoadCustom(example.attributes, text, MakeList({ 0, 1 }), contents));
		CheckCurve(contents, 0, _T("One"), x, { 2.0, 6.0 });
		CheckCurve(contents, 1, _T("Two"), x, { 20.0, 40.0 });

		CHECK(LoadCustom(example.attributes, text, MakeList({ 1 }), contents));
		CheckCurve(contents, 0, _T("Two"), x, { 20.0, 40.0 });

		// Time isn't in the first column
		CHECK(LoadCustom(example.attributes + "TIME_COLUMN=\"1\"", "A,Time,C\n10," + example.first
			+ ",100\n20," + example.second + ",200\n", MakeList({ 0, 1 }), contents));
		CheckCurve(contents, 0, _T("One"), x, { 20.0, 40.0 });
		CheckCurve(contents, 1, _T("Two"), x, { 1000.0, 2000.0 });
		CHECK(DialogAnswers::messages.IsEmpty());
	}
}

TEST(AsynchronousDataSkipsBlankCells)
{
	if (wxFileExists(_T("CustomFormats.xml")))
		return;// Don't replace the user's file

	FileLoader::Contents contents;
	CHECK(LoadCustom("ASYNC=\"TRUE\"", "A,B,C\n0,1,2\n1,,4\n2,5,\n\n", MakeList({ 0, 1 }), contents));
	CheckCurve(contents, 0, _T("One"), { 0.0, 2.0 }, { 2.0, 10.0 });
	CheckCurve(contents, 1, _T("Two"), { 0.0, 1.0 }, { 20.0, 40.0 });
}

TEST(XMLChannelsAndScales)
{
	if (wxFileExists(_T("CustomFormats.xml")))
		return;// Don't replace the user's file

	const TextFile format("CustomFormats.xml", "<?xml version=\"1.0\"?><CUSTOM_FORMATS VERSION=\"1\">"
		"<FORMAT NAME=\"Test\" XML=\"TRUE\" DELIMITER=\";\" XDATA_NODE=\"x\" XDATA_KEY=\"v\" YDATA_NODE=\"y\" "
		"YDATA_KEY=\"v\" CHANNEL_PARENT_NODE=\"list\" CHANNEL_NODE=\"channel\" CODE_KEY=\"id\">"
		"<IDENTIFIER LOCATION=\"ROOT\">data</IDENTIFIER><CHANNEL CODE=\"b\" NAME=\"Two\" DISCARD_CODE=\"TRUE\" "
		"SCALE=\"10\"/></FORMAT></CUSTOM_FORMATS>");
	const std::string text("<?xml version=\"1.0\"?>\n<data><x v=\"0;1\"/><list><channel id=\"a\"><y v=\"1;2\"/></channel>"
		"<channel id=\"b\"><y v=\"3;4\"/></channel><channel id=\"c\"><y v=\"5;6\"/></channel></list></data>\n");
	const std::vector<double> x({ 0.0, 1.0 });
	FileLoader::Contents contents;
	CHECK(LoadText(text, MakeList({ 0, 1, 2 }), contents));
	CheckCurve(contents, 0, _T("a"), x, { 1.0, 2.0 });
	CheckCurve(contents, 1, _T("Two"), x, { 30.0, 40.0 });
	CheckCurve(contents, 2, _T("c"), x, { 5.0, 6.0 });

	CHECK(LoadText(text, MakeList({ 1 }), contents));
	CheckCurve(contents, 0, _T("Two"), x, { 30.0, 40.0 });
}

TEST(LoaderReadsLargeFilesInOrder)
{
	// Large enough to use several threads
	const int count(150000);
	std::string text("Time,A,B\n");
	for (int i = 0; i < count; ++i)
	{
		const std::string number(std::to_string(i));
		text += i % 1000 == 7 ? "\"" + number + "\"," : number + ",";
		text += number + ".5,-" + number + "\n";
	}

	FileLoader::Contents contents;
	CHECK(LoadText(text, MakeList({ 0, 1 }), contents));
	CHECK(contents.curves[0].data->GetNumberOfPoints() == static_cast<unsigned int>(count));
	bool correct(true);
	for (int i = 0; i < count; ++i)
		correct = correct && contents.curves[0].data->GetX()[i] == i
			&& contents.curves[0].data->GetY()[i] == i + 0.5 && contents.curves[1].data->GetY()[i] == -i;
	CHECK(correct);

	// Errors are reported for the correct row (the first row is the header)
	const auto position(text.find("\n100000,") + 8);
	CHECK(!LoadText(text.substr(0, position) + "x" + text.substr(position), MakeList({ 0 }), contents));
	CHECK(DialogAnswers::messages.Count() == 1);
	CHECK(!DialogAnswers::messages.IsEmpty() && DialogAnswers::messages.Last().Contains(_T("row 100002, column 2,")));
}

TEST(LoaderCombinesFiles)
{
	const TextFile first("lp2dA.csv", "Time [sec],A,B\n0,1,2\n1,3,4\n");
	const TextFile second("lp2dB.csv", "Time [sec],A,B\n0,5,6\n1,7,8\n");
	int count(0);
	FileLoader loader([&count](DataFile& file, DataFile::SelectionData& selection)
	{
		++count;
		SelectAll(file, selection);
	});
	loader.RegisterAllBuiltInFileTypes();

	wxArrayString files;
	files.Add(_T("lp2dA.csv"));
	files.Add(_T("lp2dB.csv"));
	FileLoader::Contents contents;
	CHECK(loader.Load(files, true, contents));
	CHECK_NEAR(count, 1, 0);// Columns are the same, so only one selection is required
	CHECK_TEXT(contents.xLabel, _T("Time [sec]"));
	CHECK(contents.curves.size() == 4);
	if (contents.curves.size() == 4)
	{
		CHECK_TEXT(contents.curves[1].name, _T("B : lp2dA.csv"));
		CHECK_TEXT(contents.curves[2].name, _T("A : lp2dB.csv"));
		CHECK_NEAR(contents.curves[3].data->GetY()[1], 8.0, 0.0);
	}
	CHECK(loader.GetLastFiles() == files);
}

TEST(LoaderCanBeCancelled)
{
	const TextFile file("lp2dA.csv", "Time [sec],A,B\n0,1,2\n1,3,4\n");
	FileLoader loader([](DataFile&, DataFile::SelectionData& selection) { selection.selections.Clear(); });
	loader.RegisterAllBuiltInFileTypes();

	const wxString name(_T("lp2dA.csv"));
	FileLoader::Contents contents;
	CHECK(!loader.Load(wxArrayString(1, &name), true, contents));
	CHECK(contents.curves.empty());
	CHECK(loader.GetLastFiles().IsEmpty());
}

TEST(LoaderReadsExportedFile)
{
	for (const auto& name : { wxString(_T("lp2dExport.csv")), wxString(_T("lp2dExport.txt")) })
	{
		PlotModel model;
		model.AddCurve(MakeDataset({ 0.0, 1.0, 2.0 }, { 0.125, -3.5, 1.0e8 }), _T("Speed"));
		CHECK(FileLoader::Export(name, model, _T("Time [sec]")));

		FileLoader loader(SelectAll);
		loader.RegisterAllBuiltInFileTypes();
		FileLoader::Contents contents;
		CHECK(loader.Load(wxArrayString(1, &name), true, contents));
		remove(name.mb_str());
		CHECK(contents.curves.size() == 1);
		if (contents.curves.size() == 1)
		{
			CHECK_TEXT(contents.curves[0].name, _T("Speed"));
			CHECK(contents.curves[0].data->GetY() == model.GetData(0).GetY());
			CHECK(contents.curves[0].data->GetX() == model.GetData(0).GetX());
		}
	}
}

TEST(ExportLabelsFrequencyData)
{
	PlotModel model;
	model.AddCurve(MakeDataset({ 0.0, 1.0 }, { 2.0, 3.0 }), _T("a, b"));
	model.AddCurve(MakeDataset({ 0.0 }, { 4.0 }), _T("FFT(a)"));
	const char* name("lp2dExport.csv");
	CHECK(FileLoader::Export(name, model, _T("Time [sec]")));

	std::string lines[3];
	{
		std::ifstream file(name);
		for (auto& line : lines)
			std::getline(file, line);
	}
	remove(name);
	CHECK_TEXT(lines[0], _T("Time [sec],a; b,Frequency [Hz],FFT(a)"));
	CHECK_TEXT(lines[1], _T("0,2,0,4"));
	CHECK_TEXT(lines[2], _T("1,3,,"));
}

TEST(TemporaryFileContainsText)
{
	wxString name;
	CHECK(FileLoader::WriteTemporaryFile(_T("a,b\n1,2\n"), name));
	std::string line;
	{
		std::ifstream file(name.mb_str());
		std::getline(file, line);
	}
	CHECK(line == "a,b");
	CHECK(remove(name.mb_str()) == 0);
}
