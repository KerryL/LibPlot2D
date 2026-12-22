/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  guiInterface.cpp
// Date:  12/9/2016
// Auth:  K. Loux
// Desc:  Manages interactions between plot mGrid and plot renderings, handles
//        context menus, etc.

// Local headers
#include "lp2d/gui/guiInterface.h"
#include "lp2d/gui/createSignalDialog.h"
#include "lp2d/gui/fftDialog.h"
#include "lp2d/gui/filterDialog.h"
#include "lp2d/gui/frfDialog.h"
#include "lp2d/gui/rangeLimitsDialog.h"
#include "lp2d/gui/rolloverSelectionDialog.h"
#include "lp2d/utilities/math/expressionTree.h"
#include "lp2d/utilities/math/plotMath.h"
#include "lp2d/utilities/signals/curveOperations.h"
#include "lp2d/utilities/guiUtilities.h"
#include "lp2d/libPlot2D.h"

// wxWidgets headers
#include <wx/wx.h>
#include <wx/file.h>

// Standard C++ headers
#include <algorithm>

namespace LibPlot2D
{

//=============================================================================
// Class:			GuiInterface
// Function:		GuiInterface
//
// Description:		Constructor for GuiInterface class.
//
// Input Arguments:
//		owner	= wxFrame*
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
GuiInterface::GuiInterface(wxFrame* owner) : mOwner(owner),
	mFileLoader([owner](DataFile& file, DataFile::SelectionData& selection)
	{
		file.GetSelectionsFromUser(selection, owner);
	})
{
}

//=============================================================================
// Class:			GuiInterface
// Function:		~GuiInterface
//
// Description:		Destructor for GuiInterface class.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
GuiInterface::~GuiInterface()
{
	// The renderer often outlives this, because it is owned by another window
	if (mRenderer)
		mRenderer->Unbind(CURSORS_UPDATED_EVENT, &GuiInterface::OnCursorsUpdated, this);
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetPlotListGrid
//
// Description:		Sets the grid that displays the list of curves.
//
// Input Arguments:
//		grid	= PlotListGrid&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::SetPlotListGrid(PlotListGrid& grid)
{
	mGrid = &grid;
	mModel.AddObserver(grid);
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetRenderWindow
//
// Description:		Sets the window that draws the plot.
//
// Input Arguments:
//		renderer	= PlotRenderer&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::SetRenderWindow(PlotRenderer& renderer)
{
	mRenderer = &renderer;
	mRenderer->Bind(CURSORS_UPDATED_EVENT, &GuiInterface::OnCursorsUpdated, this);
	mModel.AddObserver(renderer);
}

//=============================================================================
// Class:			GuiInterface
// Function:		LoadFiles
//
// Description:		Method for loading a multiple files.
//
// Input Arguments:
//		fileList	= const wxArrayString&
//
// Output Arguments:
//		None
//
// Return Value:
//		true for files successfully loaded, false otherwise
//
//=============================================================================
bool GuiInterface::LoadFiles(const wxArrayString &fileList)
{
	FileLoader::Contents contents;
	if (!mFileLoader.Load(fileList, mModel.GetCurveCount() == 0, contents))
		return false;

	ScopedUpdate update(*this);
	if (contents.removeExisting)
		ClearAllCurves();

	for (auto& curve : contents.curves)
		AddCurve(std::move(curve.data), curve.name);

	if (mOwner)
	{
		if (fileList.Count() > 1)
			mOwner->SetTitle(_T("Multiple Files - ") + mApplicationTitle);
		else
			mOwner->SetTitle(GuiUtilities::ExtractFileNameFromPath(fileList[0]) + _T("- ") + mApplicationTitle);
	}

	mGenericXAxisLabel = contents.xLabel;
	SetXDataLabel(mGenericXAxisLabel);
	mRenderer->SaveCurrentZoom();

	return true;
}

//=============================================================================
// Class:			GuiInterface
// Function:		LoadText
//
// Description:		Public method for loading a single object from text.
//					This writes the text to a temporary file, then tries to
//					open it using normal methods.
//
// Input Arguments:
//		textData	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		true for file successfully loaded, false otherwise
//
//=============================================================================
bool GuiInterface::LoadText(const wxString &textData)
{
	wxString fileName;
	if (!FileLoader::WriteTemporaryFile(textData, fileName))
	{
		wxMessageBox(_T("Could not create temporary file '") + fileName + _T("'."),
			_T("Error Writing File"), wxICON_ERROR, mOwner);
		return false;
	}

	const bool fileLoaded(LoadFiles(wxArrayString(1, &fileName)));

	if (remove(fileName.mb_str()) != 0)
		wxMessageBox(_T("Error deleting temporary file '") + fileName + _T("'."),
			_T("Could Not Delete File"), wxICON_ERROR, mOwner);

	if (fileLoaded && mOwner)
		mOwner->SetTitle(_T("Clipboard Data - ") + mApplicationTitle);

	return fileLoaded;
}

//=============================================================================
// Class:			GuiInterface
// Function:		ReloadData
//
// Description:		Reloads the data from the last set of files loaded.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ReloadData()
{
	// Copy the list, because it's replaced when files are loaded
	const wxArrayString fileList(mFileLoader.GetLastFiles());
	if (!fileList.IsEmpty())
		LoadFiles(fileList);
}

//=============================================================================
// Class:			GuiInterface
// Function:		ClearAllCurves
//
// Description:		Removes all curves from the plot.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ClearAllCurves()
{
	mModel.RemoveAllCurves();
}

//=============================================================================
// Class:			GuiInterface
// Function:		AddCurve
//
// Description:		Adds a new dataset to the plot, created by operating on
//					existing datasets.
//
// Input Arguments:
//		mathString	= wxString describing the desired math operations
//		name		= wxString to use for the display name
//		visible		= const bool& flag indicating whether or not the curve is
//					  initially visible
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::AddCurve(wxString mathString, wxString name,
	const bool& visible)
{
	// String will be empty if the user cancelled
	if (mathString.IsEmpty())
		return;

	// Parse string and determine what the new dataset should look like
	ExpressionTree expression(&mModel.GetDatasets());
	std::unique_ptr<Dataset2D> mathChannel(std::make_unique<Dataset2D>());

	double xAxisFactor;
	GetXAxisScalingFactor(xAxisFactor);// No warning here:  it's only an issue for FFTs and filters; warning are generated then

	wxString errors = expression.Solve(mathString, *mathChannel, xAxisFactor);

	if (!errors.IsEmpty())
	{
		wxMessageBox(_T("Could not solve expression:\n\n") + errors,
			_T("Error Solving Expression"), wxICON_ERROR, mOwner);
		DisplayMathChannelDialog(mathString);
		return;
	}

	if (name.IsEmpty())
		name = mathString.Upper();

	AddCurve(std::move(mathChannel), name, visible);
}

//=============================================================================
// Class:			GuiInterface
// Function:		AddCurve
//
// Description:		Adds an existing dataset to the plot.
//
// Input Arguments:
//		data	= std::unique_ptr<Dataset2D> to add
//		name	= wxString specifying the label for the curve
//		visible	= const bool& flag indicating whether or not the curve is
//				  initially visible
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::AddCurve(std::unique_ptr<Dataset2D> data, wxString name, const bool& visible)
{
	ScopedUpdate update(*this);
	if (mModel.GetCurveCount() == 0 && mShowingFrequencyLabel)
		SetXDataLabel(mCurrentFileFormat);// Label is left from curves that no longer exist
	mModel.AddCurve(std::move(data), name, visible);
}

//=============================================================================
// Class:			GuiInterface
// Function:		HideAllCurves
//
// Description:		Sets visibility to false for all curves.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::HideAllCurves()
{
	ScopedUpdate update(*this);
	for (unsigned int i = 0; i < mModel.GetCurveCount(); ++i)
	{
		CurveStyle style(mModel.GetStyle(i));
		style.visible = false;
		mModel.SetStyle(i, style);
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		RemoveCurve
//
// Description:		Removes a curve from the plot.
//
// Input Arguments:
//		i	= const unsigned int& specifying curve to remove
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::RemoveCurve(const unsigned int &i)
{
	mModel.RemoveCurve(i);
}

//=============================================================================
// Class:			GuiInterface
// Function:		RemoveCurves
//
// Description:		Removes a set of curves from the plot.
//
// Input Arguments:
//		curves	= wxArrayInt
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::RemoveCurves(wxArrayInt curves)
{
	// Remove from the end of the list first, so the other indices remain valid
	std::vector<unsigned int> indices(GetCurveIndices(curves));
	std::sort(indices.rbegin(), indices.rend());

	ScopedUpdate update(*this);
	for (const auto& index : indices)
		RemoveCurve(index);
}

//=============================================================================
// Class:			GuiInterface
// Function:		RemoveSelectedCurves
//
// Description:		Removes the selected curves from the plot list.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::RemoveSelectedCurves()
{
	if (mGrid)
		RemoveCurves(mGrid->GetSelectedRows());
}

//=============================================================================
// Class:			GuiInterface
// Function:		GetCurveIndices
//
// Description:		Converts from grid rows to curve indices.  The first row (X data) is
//					ignored.
//
// Input Arguments:
//		rows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::vector<unsigned int>
//
//=============================================================================
std::vector<unsigned int> GuiInterface::GetCurveIndices(const wxArrayInt& rows)
{
	std::vector<unsigned int> indices;
	for (const auto& row : rows)
	{
		if (row > 0)
			indices.push_back(row - 1);
	}
	return indices;
}

//=============================================================================
// Class:			GuiInterface
// Function:		UpdateCursorValues
//
// Description:		Updates the values for the cursors and their differences
//					in the options mGrid.
//
// Input Arguments:
//		leftVisible		= const bool& indicating whether or not the left
//						  cursor is visible
//		rightVisible	= const bool& indicating whether or not the right
//						  cursor is visible
//		leftValue		= const double& giving the value of the left cursor
//		rightValue		= const double& giving the value of the right cursor
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::UpdateCursorValues(const bool &leftVisible, const bool &rightVisible,
		const double &leftValue, const double &rightValue)
{
	if (mGrid)
		mGrid->UpdateCursorValues(leftVisible, rightVisible, leftValue, rightValue);
}

//=============================================================================
// Class:			GuiInterface
// Function:		OnCursorsUpdated
//
// Description:		Displays the cursor values after the plot is updated.
//
// Input Arguments:
//		event	= wxCommandEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::OnCursorsUpdated(wxCommandEvent& event)
{
	UpdateCursorValues(mRenderer->GetLeftCursorVisible(), mRenderer->GetRightCursorVisible(),
		mRenderer->GetLeftCursorValue(), mRenderer->GetRightCursorValue());
	event.Skip();
}

//=============================================================================
// Class:			GuiInterface
// Function:		ExportData
//
// Description:		Exports the data to file.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::RegisterAllBuiltInFileTypes()
{
	mFileLoader.RegisterAllBuiltInFileTypes();
}

//=============================================================================
// Class:			GuiInterface
// Function:		ExportData
//
// Description:		Exports the data to file.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ExportData()
{
	wxString wildcard(_T("Comma Separated (*.csv)|*.csv"));
	wildcard.append("|Tab Delimited (*.txt)|*.txt");

	wxArrayString pathAndFileName = GuiUtilities::GetFileNameFromUser(mOwner, _T("Save As"),
		wxEmptyString, wxEmptyString, wildcard, wxFD_SAVE);

	if (pathAndFileName.Count() == 0)
		return;

	if (wxFile::Exists(pathAndFileName[0]))
	{
		if (wxMessageBox(_T("File exists.  Overwrite?"), _T("Overwrite File?"), wxYES_NO, mOwner) == wxNO)
			return;
	}

	if (!FileLoader::Export(pathAndFileName[0], mModel, mGenericXAxisLabel))
		wxMessageBox(_T("Could not open '") + pathAndFileName[0] + _T("' for output."),
			_T("Error Writing File"), wxICON_ERROR, mOwner);
}

//=============================================================================
// Class:			GuiInterface
// Function:		GenerateFRF
//
// Description:		Generates a frequency response function.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::GenerateFRF()
{
	double factor;
	if (!GetXAxisScalingFactor(factor))
		// Warn the user if we cannot determine the time units, but create the plot anyway
		wxMessageBox(_T("Warning:  Unable to identify X-axis units!  Frequency may be incorrectly scaled!"),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	wxArrayString descriptions;
	for (unsigned int i = 0; i < mModel.GetCurveCount(); ++i)
		descriptions.Add(mModel.GetName(i));

	FRFDialog dialog(mOwner, descriptions);
	if (dialog.ShowModal() != wxID_OK)
		return;

	const Dataset2D& input(mModel.GetData(dialog.GetInputIndex()));
	const Dataset2D& output(mModel.GetData(dialog.GetOutputIndex()));
	if (!PlotMath::XDataConsistentlySpaced(input) || !PlotMath::XDataConsistentlySpaced(output))
		wxMessageBox(_T("Warning:  X-data is not consistently spaced.  Results may be unreliable."),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	CurveOperations::FRFOptions options;
	options.averages = dialog.GetNumberOfAverages();
	options.computePhase = dialog.GetComputePhase();
	options.computeCoherence = dialog.GetComputeCoherence();
	options.moduloPhase = dialog.GetModuloPhase();
	auto response(CurveOperations::FRF(input, output, options, factor));

	const wxString name(wxString::Format("[%u] to [%u]", dialog.GetInputIndex() + 1, dialog.GetOutputIndex() + 1));
	ScopedUpdate update(*this);
	AddFrequencyCurve(std::move(response.amplitude), _T("FRF Amplitude, ") + name + _T(", [dB]"));
	if (response.phase)
		AddFrequencyCurve(std::move(response.phase), _T("FRF Phase, ") + name + _T(", [deg]"));
	if (response.coherence)
		AddFrequencyCurve(std::move(response.coherence), _T("FRF Coherence, ") + name + _T(", [-]"));
}

//=============================================================================
// Class:			GuiInterface
// Function:		CreateSignal
//
// Description:		Displays dialog for creating various signals.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::CreateSignal()
{
	double startTime(0.0);// [sec]
	double duration(10.0);// [sec]
	double sampleRate(100.0);// [Hz]

	double factor(1.0);
	if (mModel.GetCurveCount() > 0)
	{
		GetXAxisScalingFactor(factor);

		// Use first curve to pull time and frequency information
		sampleRate = 1.0 / PlotMath::GetAverageXSpacing(*mModel.GetDatasets()[0]) * factor;
		startTime = mModel.GetDatasets()[0]->GetX()[0] / factor;
		duration = mModel.GetDatasets()[0]->GetX().back() / factor - startTime;
	}

	CreateSignalDialog dialog(mOwner, startTime, duration, sampleRate);

	if (dialog.ShowModal() != wxID_OK)
		return;

	dialog.GetSignal()->MultiplyXData(factor);
	AddCurve(std::move(dialog.GetSignal()), dialog.GetSignalName());

	// Set time units if it hasn't been done already
	double dummy;
	if (!GetXAxisScalingFactor(dummy))
	{
		mGenericXAxisLabel = _T("Time [sec]");
		SetXDataLabel(mGenericXAxisLabel);
		//plotArea->SaveCurrentZoom();// TODO:  Is this necessary?
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		AddFrequencyCurve
//
// Description:		Adds a curve without markers.
//
// Input Arguments:
//		data	= std::unique_ptr<Dataset2D>
//		name	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::AddFrequencyCurve(std::unique_ptr<Dataset2D> data, const wxString& name)
{
	ScopedUpdate update(*this);
	AddCurve(std::move(data), name);

	const unsigned int index(mModel.GetCurveCount() - 1);
	CurveStyle style(mModel.GetStyle(index));
	style.markerSize = 0;
	mModel.SetStyle(index, style);
}

//=============================================================================
// Class:			GuiInterface
// Function:		AddModifiedCurves
//
// Description:		Adds a new curve for each of the selected curves.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//		operation		= const std::function<std::unique_ptr<Dataset2D>(const Dataset2D&)>&
//		prefix			= const wxString&, text to add before the original name
//		suffix			= const wxString&, text to add after the original name
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::AddModifiedCurves(const wxArrayInt& selectedRows,
	const std::function<std::unique_ptr<Dataset2D>(const Dataset2D&)>& operation,
	const wxString& prefix, const wxString& suffix)
{
	ScopedUpdate update(*this);
	for (const auto& curve : GetCurveIndices(selectedRows))
		AddCurve(operation(mModel.GetData(curve)), prefix + mModel.GetName(curve) + suffix);
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetTimeUnits
//
// Description:		Available for the user to clarify the time units when we
//					are unable to determine them easily from the input file.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::SetTimeUnits()
{
	double f;
	wxString units;

	// Check to see if we already have some confidence in our x-axis units
	if (GetXAxisScalingFactor(f, &units))
	{
		// Ask the user to confirm, since we don't think we need their help
		if (wxMessageBox(_T("Time units are being interpreted as ") + units +
			_T(", are you sure you want to change them?"), _T("Are You Sure?"), wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, mOwner) == wxNO)
			return;
	}

	// Ask the user to specify the correct units
	wxString userUnits;
	userUnits = ::wxGetTextFromUser(_T("Specify time units (e.g. \"msec\" or \"minutes\")"),
		_T("Specify Units"), _T("seconds"), mOwner);

	// If the user cancelled, we will have a blank string
	if (userUnits.IsEmpty())
		return;

	if (!SetTimeUnits(userUnits))
		wxMessageBox(_T("Could not understand units \"") + userUnits + _T("\"."), _T("Error Setting Units"), wxICON_ERROR, mOwner);
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetTimeUnits
//
// Description:		Available for the user to clarify the time units when we
//					are unable to determine them easily from the input file.
//
// Input Arguments:
//		unitString	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true for success
//
//=============================================================================
bool GuiInterface::SetTimeUnits(const wxString& unitString)
{
	const wxString previousLabel(mGenericXAxisLabel);
	mGenericXAxisLabel = _T("Time [") + unitString + _T("]");
	SetXDataLabel(mGenericXAxisLabel);

	double f;
	if (!GetXAxisScalingFactor(f, nullptr))
	{
		mGenericXAxisLabel = previousLabel;
		SetXDataLabel(mGenericXAxisLabel);
		return false;
	}

	return true;
}

//=============================================================================
// Class:			GuiInterface
// Function:		ScaleXData
//
// Description:		Scales the X-data by the specified factor.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ScaleXData(const wxArrayInt& selectedRows)
{
	double factor(0.0);
	wxString factorText(_T("0.0"));

	while (!factorText.ToDouble(&factor) || factor == 0.0)
	{
		factorText = ::wxGetTextFromUser(_T("Specify scaling factor:"),
		_T("Specify Factor"), _T("1"), mOwner);
		if (factorText.IsEmpty())
			return;
	}

	ScopedUpdate update(*this);

	// If applied to the row 0, apply to all curves
	if (selectedRows.Count() == 1 && selectedRows[0] == 0)
	{
		const unsigned int count(mModel.GetCurveCount());
		unsigned int i;
		for (i = 0; i < count; ++i)
		{
			mModel.AddCurve(CurveOperations::ScaleX(mModel.GetData(i), factor),
				wxString(mModel.GetName(i)), CurveStyle(mModel.GetStyle(i)));
		}

		for (i = count; i > 0; --i)
			RemoveCurve(i - 1);
	}
	// If applied to any other row, apply only to that row (by duplicating curve)
	else
		AddModifiedCurves(selectedRows, [&factor](const Dataset2D& data)
		{
			return CurveOperations::ScaleX(data, factor);
		}, wxEmptyString, wxString::Format(", X-scaled by %f", factor));
}

//=============================================================================
// Class:			GuiInterface
// Function:		PlotDerivative
//
// Description:		Adds a curve showing the derivative of the selected mGrid
//					row to the plot.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::PlotDerivative(const wxArrayInt& selectedRows)
{
	AddModifiedCurves(selectedRows, CurveOperations::Derivative, _T("d/dt("), _T(")"));
}

//=============================================================================
// Class:			GuiInterface
// Function:		PlotIntegral
//
// Description:		Adds a curve showing the integral of the selected mGrid
//					row to the plot.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::PlotIntegral(const wxArrayInt& selectedRows)
{
	AddModifiedCurves(selectedRows, CurveOperations::Integral, _T("integral("), _T(")"));
}

//=============================================================================
// Class:			GuiInterface
// Function:		PlotRMS
//
// Description:		Adds a curve showing the RMS of the selected mGrid
//					row to the plot.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::PlotRMS(const wxArrayInt& selectedRows)
{
	AddModifiedCurves(selectedRows, CurveOperations::RMS, _T("RMS("), _T(")"));
}

//=============================================================================
// Class:			GuiInterface
// Function:		PlotFFT
//
// Description:		Adds a curve showing the FFT of the selected mGrid
//					row to the plot.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::PlotFFT(const wxArrayInt& selectedRows)
{
	for (const auto& curve : GetCurveIndices(selectedRows))
	{
		std::unique_ptr<Dataset2D> newData(GetFFTData(mModel.GetDatasets()[curve]));
		if (!newData)
			continue;

		wxString name(_T("FFT(") + mModel.GetName(curve) + _T(")"));
		AddFrequencyCurve(std::move(newData), name);
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		BitMask
//
// Description:		Creates bit mask for the specified curve.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::BitMask(const wxArrayInt& selectedRows)
{
	unsigned long bit;
	wxString bitString = wxGetTextFromUser(_T("Specify the bit to plot:"),
		_T("Bit Seleciton"), _T("0"), mOwner);
	if (bitString.IsEmpty())
		return;
	else if (!bitString.ToULong(&bit))
	{
		wxMessageBox(_T("Bit value must be a positive integer."),
			_T("Bit Selection Error"), wxICON_ERROR, mOwner);
		return;
	}

	AddModifiedCurves(selectedRows, [&bit](const Dataset2D& data)
	{
		return CurveOperations::BitMask(data, bit);
	}, wxEmptyString, _T(", Bit ") + wxString::Format("%lu", bit));
}

//=============================================================================
// Class:			GuiInterface
// Function:		TimeShift
//
// Description:		Adds a new curve equivalent to the selected curve shifted
//					by the specified amount.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::TimeShift(const wxArrayInt& selectedRows)
{
	double shift(0.0);
	wxString shiftText = ::wxGetTextFromUser(
		_T("Specify the time to add to time data in original data:\n")
		_T("Use same units as time series.  Positive values shift curve to the right."),
		_T("Time Shift"), _T("0"), mOwner);

	if (!shiftText.ToDouble(&shift) || shift == 0.0)
		return;

	AddModifiedCurves(selectedRows, [&shift](const Dataset2D& data)
	{
		return CurveOperations::TimeShift(data, shift);
	}, wxEmptyString, _T(", t = t0 + ") + shiftText);
}

//=============================================================================
// Class:			GuiInterface
// Function:		UnwrapData
//
// Description:		Unwraps the specified curves.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::UnwrapData(const wxArrayInt& selectedRows)
{
	RolloverSelectionDialog dialog(mOwner);
	if (dialog.ShowModal() != wxID_OK)
		return;

	const double rolloverPoint(dialog.GetRolloverPoint());
	AddModifiedCurves(selectedRows, [&rolloverPoint](const Dataset2D& data)
	{
		return CurveOperations::Unwrap(data, rolloverPoint);
	}, wxEmptyString, _T(", Unwrapped at ") + wxString::Format(_T("%f"), rolloverPoint));
}

//=============================================================================
// Class:			GuiInterface
// Function:		WrapData
//
// Description:		Wraps the specified curves.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::WrapData(const wxArrayInt& selectedRows)
{
	RolloverSelectionDialog dialog(mOwner);
	if (dialog.ShowModal() != wxID_OK)
		return;

	const double rolloverPoint(dialog.GetRolloverPoint());
	AddModifiedCurves(selectedRows, [&rolloverPoint](const Dataset2D& data)
	{
		return CurveOperations::Wrap(data, rolloverPoint);
	}, wxEmptyString, _T(", Wrapped at ") + wxString::Format(_T("%f"), rolloverPoint));
}

//=============================================================================
// Class:			GuiInterface
// Function:		FilterCurves
//
// Description:		Displays a dialog allowing the user to specify the filter,
//					and adds the filtered curve to the plot.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::FilterCurves(const wxArrayInt& selectedRows)
{
	FilterParameters filterParameters(DisplayFilterDialog());
	if (filterParameters.order == 0)
		return;

	// Create new dataset containing the FFT of dataset and add it to the plot
	for (const auto& curve : GetCurveIndices(selectedRows))
	{
		std::unique_ptr<Dataset2D> newData(ApplyFilter(filterParameters, mModel.GetData(curve)));

		wxString name = FilterDialog::GetFilterNamePrefix(filterParameters)
			+ _T(" (") + mModel.GetName(curve) + _T(")");
		AddCurve(std::move(newData), name);
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		FitCurves
//
// Description:		Fits a curve to the dataset selected in the mGrid control.
//					User is asked to specify the order of the fit.
//
// Input Arguments:
//		selectedRows	= const wxArrayInt&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::FitCurves(const wxArrayInt& selectedRows)
{
	// Ask the user what order to use for the polynomial
	unsigned long order;
	wxString orderString = ::wxGetTextFromUser(_T("Specify the order of the polynomial fit:"),
		_T("Polynomial Curve Fit"), _T("2"), mOwner);

	// If cancelled, the orderString will be empty.  It is possible that the user cleared the textbox
	// and clicked OK, but we'll ignore this case since we can't tell the difference
	if (orderString.IsEmpty())
		return;

	if (!orderString.ToULong(&order))
	{
		wxMessageBox(_T("ERROR:  Order must be a positive integer!"), _T("Error Fitting Curve"), wxICON_ERROR, mOwner);
		return;
	}

	ScopedUpdate update(*this);
	for (const auto& curve : GetCurveIndices(selectedRows))
	{
		CurveFit::PolynomialFit fit;
		std::unique_ptr<Dataset2D> newData(CurveOperations::Fit(mModel.GetData(curve), order, fit));
		AddCurve(std::move(newData), CurveOperations::GetFitName(fit, curve + 1));
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		DisplayMathChannelDialog
//
// Description:		Displays an input dialog that allows the user to enter a
//					math expression.  If an expression is entered, it attempts
//					to add the channel.
//
// Input Arguments:
//		defaultInput	= wxString (optional)
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::DisplayMathChannelDialog(wxString defaultInput)
{
	// Display input dialog in which user can specify the math desired
	wxString message(_T("Enter the math you would like to perform:\n\n"));
	message.Append(_T("    Use [x] notation to specify channels, where x = 0 is Time, x = 1 is the first data channel, etc.\n"));
	message.Append(_T("    Valid operations are: +, -, *, /, %, ddt, int, fft and trigonometric functions.\n"));
	message.Append(_T("    Use () to specify order of operations"));

	AddCurve(::wxGetTextFromUser(message, _T("Specify Math Channel"), defaultInput, mOwner));
}

//=============================================================================
// Class:			GuiInterface
// Function:		DisplayAxisRangeDialog
//
// Description:		Displays an input dialog that allows the user to set the
//					range for an axis.
//
// Input Arguments:
//		axis	= const PlotRenderer::PlotContext& specifying the axis which is to be resized
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::DisplayAxisRangeDialog(const PlotRenderer::PlotContext &axis)
{
	double min, max;
	if (!mRenderer->GetCurrentAxisRange(axis, min, max))
		return;

	RangeLimitsDialog dialog(mOwner, min, max);
	if (dialog.ShowModal() != wxID_OK)
		return;

	// Get the new limits (and correct if they entered the larger value in the min box)
	if (dialog.GetMinimum() < dialog.GetMaximum())
	{
		min = dialog.GetMinimum();
		max = dialog.GetMaximum();
	}
	else
	{
		max = dialog.GetMinimum();
		min = dialog.GetMaximum();
	}

	// Make sure the limits aren't equal
	if (min == max)
	{
		wxMessageBox(_T("ERROR:  Limits must unique!"), _T("Error Setting Limits"), wxICON_ERROR, mOwner);
		return;
	}

	mRenderer->SetNewAxisRange(axis, min, max);
	mRenderer->SaveCurrentZoom();
}

//=============================================================================
// Class:			GuiInterface
// Function:		ForceEqualAxisScaling
//
// Description:		Forces x- and y-axis scaling to be equal
//
// Input Arguments:
//		scalingEqual	= const bool&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ForceEqualAxisScaling(const bool& scalingEqual)
{
	mRenderer->SetEqualScaling(scalingEqual);
}

//=============================================================================
// Class:			GuiInterface
// Function:		DisplayFilterDialog
//
// Description:		Dispalys a dialog box allowing the user to specify a filter,
//					returns the specified parameters.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		FilterParameters describing the user-specified filter (order = 0 for cancelled dialog)
//
//=============================================================================
FilterParameters GuiInterface::DisplayFilterDialog()
{
	FilterDialog dialog(mRenderer);
	if (dialog.ShowModal() != wxID_OK)
	{
		FilterParameters parameters;
		parameters.order = 0;
		return parameters;
	}

	return dialog.GetFilterParameters();
}

//=============================================================================
// Class:			GuiInterface
// Function:		ApplyFilter
//
// Description:		Applies the specified filter, and warns the user if the result may
//					be inaccurate.
//
// Input Arguments:
//		parameters	= const FilterParameters&
//		data		= const Dataset2D&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> GuiInterface::ApplyFilter(const FilterParameters &parameters,
	const Dataset2D& data)
{
	double factor;
	if (!GetXAxisScalingFactor(factor))
		wxMessageBox(_T("Warning:  Unable to identify X-axis units!  Cutoff frequency may be incorrect!"),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	if (!PlotMath::XDataConsistentlySpaced(data))
		wxMessageBox(_T("Warning:  X-data is not consistently spaced.  Results may be unreliable."),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	return CurveOperations::ApplyFilter(data, std::string(parameters.numerator.mb_str()),
		std::string(parameters.denominator.mb_str()), parameters.phaseless, factor);
}

//=============================================================================
// Class:			GuiInterface
// Function:		UpdateLegend
//
// Description:		Updates the contents of the legend actor.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::UpdateLegend()
{
	if (mRenderer)
		mRenderer->UpdateLegend();
}

//=============================================================================
// Class:			GuiInterface::ScopedUpdate
// Function:		ScopedUpdate
//
// Description:		Constructor for ScopedUpdate class.  Defers display updates
//					for as long as the object exists.
//
// Input Arguments:
//		guiInterface	= GuiInterface&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
GuiInterface::ScopedUpdate::ScopedUpdate(GuiInterface& guiInterface)
	: mGuiInterface(guiInterface)
{
	mGuiInterface.mModel.BeginUpdate();
}

//=============================================================================
// Class:			GuiInterface::ScopedUpdate
// Function:		~ScopedUpdate
//
// Description:		Destructor for ScopedUpdate class.  Performs any updates
//					that were deferred.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
GuiInterface::ScopedUpdate::~ScopedUpdate()
{
	mGuiInterface.mModel.EndUpdate();
}

//=============================================================================
// Class:			GuiInterface
// Function:		UnitStringToFactor
//
// Description:		Converts from a unit string to a factor value.
//
// Input Arguments:
//		unit	= const wxString&
//
// Output Arguments:
//		factor	= double&
//
// Return Value:
//		bool, true if unit can be converted, false otherwise
//
//=============================================================================
bool GuiInterface::UnitStringToFactor(const wxString &unit, double &factor)
{
	// We'll recognize the following units:
	// h, hr, hours -> factor = 1.0 / 3600.0
	// m, min, minutes -> factor = 1.0 / 60.0
	// s, sec, seconds -> factor = 1.0
	// ms, msec, milliseconds -> factor = 1000.0
	// us, usec, microseconds -> factor = 1000000.0

	if (unit.CmpNoCase(_T("h")) == 0 || unit.CmpNoCase(_T("hr")) == 0 || unit.CmpNoCase(_T("hours")) == 0)
		factor = 1.0 / 3600.0;
	else if (unit.CmpNoCase(_T("m")) == 0 || unit.CmpNoCase(_T("min")) == 0 || unit.CmpNoCase(_T("minutes")) == 0)
		factor = 1.0 / 60.0;
	else if (unit.CmpNoCase(_T("s")) == 0 || unit.CmpNoCase(_T("sec")) == 0 || unit.CmpNoCase(_T("seconds")) == 0)
		factor = 1.0;
	else if (unit.CmpNoCase(_T("ms")) == 0 || unit.CmpNoCase(_T("msec")) == 0 || unit.CmpNoCase(_T("milliseconds")) == 0)
		factor = 1000.0;
	else if (unit.CmpNoCase(_T("us")) == 0 || unit.CmpNoCase(_T("usec")) == 0 || unit.CmpNoCase(_T("microseconds")) == 0)
		factor = 1000000.0;
	else
	{
		// Assume a factor of 1
		factor = 1.0;
		return false;
	}

	return true;
}

//=============================================================================
// Class:			GuiInterface
// Function:		GetFFTData
//
// Description:		Returns a dataset containing an FFT of the specified data.
//
// Input Arguments:
//		data	= const std::unique_ptr<const Dataset2D>&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> GuiInterface::GetFFTData(
	const std::unique_ptr<const Dataset2D>& data)
{
	double factor;
	if (!GetXAxisScalingFactor(factor))
		// Warn the user if we cannot determine the time units, but create the plot anyway
		wxMessageBox(_T("Warning:  Unable to identify X-axis units!  Frequency may be incorrectly scaled!"),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	LibPlot2D::FFTDialog dialog(mOwner, data->GetNumberOfPoints(),
		data->GetNumberOfZoomedPoints(mRenderer->GetXMin(), mRenderer->GetXMax()),
		data->GetAverageDeltaX() / factor);

	if (dialog.ShowModal() != wxID_OK)
		return nullptr;

	if (!LibPlot2D::PlotMath::XDataConsistentlySpaced(*data))
		wxMessageBox(_T("Warning:  X-data is not consistently spaced.  Results may be unreliable."),
			_T("Accuracy Warning"), wxICON_WARNING, mOwner);

	CurveOperations::FFTOptions options;
	options.window = dialog.GetFFTWindow();
	options.windowSize = dialog.GetWindowSize();
	options.overlap = dialog.GetOverlap();
	options.subtractMean = dialog.GetSubtractMean();

	if (dialog.GetUseZoomedData())
		return CurveOperations::FFT(*GetXZoomedDataset(data), options, factor);
	return CurveOperations::FFT(*data, options, factor);
}

//=============================================================================
// Class:			GuiInterface
// Function:		GetXZoomedDataset
//
// Description:		Returns a dataset containing only the data within the
//					current zoomed x-limits.
//
// Input Arguments:
//		fullData	= const std::unique_ptr<const Dataset2D>&
//
// Output Arguments:
//		None
//
// Return Value:
//		std::unique_ptr<Dataset2D>
//
//=============================================================================
std::unique_ptr<Dataset2D> GuiInterface::GetXZoomedDataset(
	const std::unique_ptr<const Dataset2D>& fullData) const
{
	return CurveOperations::CropX(*fullData, mRenderer->GetXMin(), mRenderer->GetXMax());
}

//=============================================================================
// Class:			GuiInterface
// Function:		ShowAppropriateXLabel
//
// Description:		Updates the x-axis label as necessary.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::ShowAppropriateXLabel()
{
	// If the only visible curves are frequency plots, change the x-label
	bool showFrequencyLabel(false);
	for (unsigned int i = 0; i < mModel.GetCurveCount(); ++i)
	{
		if (!mModel.GetStyle(i).visible)
			continue;

		const wxString prefix(mModel.GetName(i).Mid(0, 3));
		showFrequencyLabel = prefix.CmpNoCase(_T("FFT")) == 0 || prefix.CmpNoCase(_T("FRF")) == 0;
		if (!showFrequencyLabel)
			break;
	}

	if (showFrequencyLabel)
		SetXDataLabel(FileFormat::Frequency);
	else
		SetXDataLabel(mCurrentFileFormat);
}

//=============================================================================
// Class:			GuiInterface
// Function:		GetXAxisScalingFactor
//
// Description:		Attempts to determine the scaling factor required to convert
//					the X-axis into seconds (assuming X-axis has units of time).
//
// Input Arguments:
//		None
//
// Output Arguments:
//		factor	= double&, scaling factor
//		label	= wxString*, pointer to string, to be populated with the unit string
//
// Return Value:
//		bool; true for success, false otherwise
//
//=============================================================================
bool GuiInterface::GetXAxisScalingFactor(double &factor, wxString *label)
{
	if (XScalingFactorIsKnown(factor, label))
		return true;

	wxString unit = ExtractUnitFromDescription(mGenericXAxisLabel);

	unit = unit.Trim().Trim(false);
	if (label)
		label->assign(unit);

	return UnitStringToFactor(unit, factor);
}

//=============================================================================
// Class:			GuiInterface
// Function:		XScalingFactorIsKnown
//
// Description:		If the x-axis scaling factor is known, determines its value.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		factor	= double&
//		label	= wxString*
//
// Return Value:
//		bool, true if known, false otherwise
//
//=============================================================================
bool GuiInterface::XScalingFactorIsKnown(double &factor, wxString *label) const
{
	if (mCurrentFileFormat == FileFormat::Baumuller)
	{
		factor = 1000.0;
		if (label)
			label->assign(_T("msec"));
		return true;
	}
	else if (mCurrentFileFormat == FileFormat::Kollmorgen)
	{
		factor = 1.0;
		if (label)
			label->assign(_T("sec"));
		return true;
	}

	return false;
}

//=============================================================================
// Class:			GuiInterface
// Function:		ExtractUnitFromDescription
//
// Description:		Parses the description looking for a unit string.  This
//					will recognize the following as unit strings:
//					X Series Name [unit]
//					X Series Name (unit)
//					X Series Name *delimiter* unit
//
// Input Arguments:
//		description	= const wxString&
//
// Output Arguments:
//		None
//
// Return Value:
//		wxString containing the unit porition of the description
//
//=============================================================================
wxString GuiInterface::ExtractUnitFromDescription(const wxString &description)
{
	wxString unit;
	if (FindWrappedString(description, unit, '[', ']'))
		return unit;
	else if (FindWrappedString(description, unit, '(', ')'))
		return unit;

	// Check for last string following a delimiter
	wxArrayString delimiters;
	delimiters.Add(_T(","));
	delimiters.Add(_T(";"));
	delimiters.Add(_T("-"));
	delimiters.Add(_T(":"));

	for (const auto& delimiter : delimiters)
	{
		int location(description.Find(delimiter.mb_str()));
		if (location != wxNOT_FOUND && location < static_cast<int>(description.Len()) - 1)
		{
			unit = description.Mid(location + 1);
			break;
		}
	}

	return unit;
}

//=============================================================================
// Class:			GuiInterface
// Function:		FindWrappedString
//
// Description:		Determines if the specified string contains a string wrapped
//					with the specified characters.
//
// Input Arguments:
//		s		= const wxString&
//		open	= const wxChar& specifying the opening wrapping character
//		close	= const wxChar& specifying the closing warpping character
//
// Output Arguments:
//		contents	= wxString&
//
// Return Value:
//		bool, true if a wrapped string is found, false otherwise
//
//=============================================================================
bool GuiInterface::FindWrappedString(const wxString &s, wxString &contents,
	const wxChar &open, const wxChar &close)
{
	if (s.Len() < 3)
		return false;

	if (s.Last() == close)
	{
		int i;
		for (i = s.Len() - 2; i >= 0; --i)
		{
			if (s.at(i) == open)
			{
				contents = s.Mid(i + 1, s.Len() - i - 2);
				return true;
			}
		}
	}

	return false;
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetXDataLabel
//
// Description:		Sets the x-data labels to the specified string.
//
// Input Arguments:
//		label	= wxString
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::SetXDataLabel(wxString label)
{
	mShowingFrequencyLabel = false;
	mModel.SetXLabel(label);
}

//=============================================================================
// Class:			GuiInterface
// Function:		SetXDataLabel
//
// Description:		Sets the x-data labels according to the opened file type.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::SetXDataLabel(const FileFormat &format)
{
	switch (format)
	{
	case FileFormat::Frequency:
		SetXDataLabel(_T("Frequency [Hz]"));
		mShowingFrequencyLabel = true;
		break;

	default:
	case FileFormat::Generic:
	case FileFormat::Kollmorgen:
	case FileFormat::Baumuller:
		SetXDataLabel(mGenericXAxisLabel);
	}
}

//=============================================================================
// Class:			GuiInterface
// Function:		UpdateCurveProperties
//
// Description:		Updates the specified curve properties.
//
// Input Arguments:
//		index	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::UpdateCurveProperties(const unsigned int &index)
{
	mModel.SetStyle(index, CurveStyle(mModel.GetStyle(index)));
}

//=============================================================================
// Class:			GuiInterface
// Function:		Copy
//
// Description:		Copies the plot area image to the clipboard.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::Copy()
{
	mRenderer->DoCopy();
}

//=============================================================================
// Class:			GuiInterface
// Function:		Paste
//
// Description:		Pastes from the clipboard.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void GuiInterface::Paste()
{
	mRenderer->DoPaste();
}

//=============================================================================
// Class:			GuiInterface
// Function:		CurveIsVisible
//
// Description:		Returns true if the specified curve is visible.
//
// Input Arguments:
//		i	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool GuiInterface::CurveIsVisible(const unsigned int& i) const
{
	return mModel.GetStyle(i).visible;
}

//=============================================================================
// Class:			GuiInterface
// Function:		CurveIsOnRightAxis
//
// Description:		Returns true if the specified curve is plotted against the
//					right-hand axis.
//
// Input Arguments:
//		i	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool GuiInterface::CurveIsOnRightAxis(const unsigned int& i) const
{
	return mModel.GetStyle(i).rightAxis;
}

}// namespace LibPlot2D
