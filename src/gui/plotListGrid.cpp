/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotListGrid.cpp
// Date:  12/9/2016
// Auth:  K. Loux
// Desc:  Derived from wxGrid, this class displays information about plot
//        curves and provides an interface (via right-clicks) for users to
//        modify and perform actions on curves.

// Local headers
#include "lp2d/gui/plotListGrid.h"
#include "lp2d/gui/guiInterface.h"
#include "lp2d/utilities/dataset2D.h"
#include "lp2d/renderer/color.h"

// wxWidgets headers
#include <wx/colordlg.h>

// Standard C++ headers
#include <memory>

namespace LibPlot2D
{

//=============================================================================
// Class:			PlotListGrid
// Function:		Event Table
//
// Description:		Links GUI events with event handler functions.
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
BEGIN_EVENT_TABLE(PlotListGrid, wxGrid)
	// Grid events
	EVT_GRID_CELL_RIGHT_CLICK(PlotListGrid::GridRightClickEvent)
	EVT_GRID_CELL_LEFT_DCLICK(PlotListGrid::GridDoubleClickEvent)
	EVT_GRID_CELL_LEFT_CLICK(PlotListGrid::GridLeftClickEvent)
	EVT_GRID_CELL_CHANGED(PlotListGrid::GridCellChangeEvent)
	EVT_GRID_LABEL_RIGHT_CLICK(PlotListGrid::GridLabelRightClickEvent)

	// Context menu
	EVT_MENU(idContextAddMathChannel,				PlotListGrid::ContextAddMathChannelEvent)
	EVT_MENU(idContextFRF,							PlotListGrid::ContextFRFEvent)
	EVT_MENU(idContextCreateSignal,					PlotListGrid::ContextCreateSignalEvent)
	EVT_MENU(idContextSetTimeUnits,					PlotListGrid::ContextSetTimeUnitsEvent)
	EVT_MENU(idContextPlotDerivative,				PlotListGrid::ContextPlotDerivativeEvent)
	EVT_MENU(idContextPlotIntegral,					PlotListGrid::ContextPlotIntegralEvent)
	EVT_MENU(idContextPlotRMS,						PlotListGrid::ContextPlotRMSEvent)
	EVT_MENU(idContextPlotFFT,						PlotListGrid::ContextPlotFFTEvent)
	EVT_MENU(idContextScaleXData,					PlotListGrid::ContextScaleXDataEvent)
	EVT_MENU(idContextTimeShift,					PlotListGrid::ContextTimeShiftEvent)
	EVT_MENU(idContextUnwrap,						PlotListGrid::ContextUnwrapEvent)
	EVT_MENU(idContextWrap,							PlotListGrid::ContextWrapEvent)
	EVT_MENU(idContextBitMask,						PlotListGrid::ContextBitMaskEvent)

	EVT_MENU(idContextFilter,						PlotListGrid::ContextFilterEvent)
	EVT_MENU(idContextFitCurve,						PlotListGrid::ContextFitCurve)

	EVT_MENU(idContextRemoveCurve,					PlotListGrid::ContextRemoveCurveEvent)
	EVT_MENU(idContextHideAllCurves,				PlotListGrid::ContextHideAllCurvesEvent)
END_EVENT_TABLE();

//=============================================================================
// Class:			PlotListGrid
// Function:		PlotListGrid
//
// Description:		Constructor for PlotListGrid class.
//
// Input Arguments:
//		guiInterface	= GuiInterface&
//		parent			= wxWindow*
//		id				= wxWindowID
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
PlotListGrid::PlotListGrid(GuiInterface& guiInterface, wxWindow *parent,
	wxWindowID id) : wxGrid(parent, id), mGuiInterface(guiInterface)
{
	Build();
	guiInterface.SetPlotListGrid(*this);
}

//=============================================================================
// Class:			PlotListGrid
// Function:		Build
//
// Description:		Creates the grid and assigns the properties.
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
void PlotListGrid::Build()
{
	BeginBatch();

	CreateGrid(0, static_cast<int>(Column::Count), wxGrid::wxGridSelectRows);
	SetRowLabelSize(0);
	SetColFormatNumber(static_cast<int>(Column::LineSize));
	SetColFormatNumber(static_cast<int>(Column::MarkerSize));
	SetColFormatFloat(static_cast<int>(Column::LeftCursor));
	SetColFormatFloat(static_cast<int>(Column::RightCursor));
	SetColFormatFloat(static_cast<int>(Column::Difference));
	SetColFormatBool(static_cast<int>(Column::Visible));
	SetColFormatBool(static_cast<int>(Column::RightAxis));

	SetColLabelValue(static_cast<int>(Column::Name), _T("Curve"));
	SetColLabelValue(static_cast<int>(Column::Color), _T("Color"));
	SetColLabelValue(static_cast<int>(Column::LineSize), _T("Line"));
	SetColLabelValue(static_cast<int>(Column::MarkerSize), _T("Marker"));
	SetColLabelValue(static_cast<int>(Column::LeftCursor), _T("Left Cursor"));
	SetColLabelValue(static_cast<int>(Column::RightCursor), _T("Right Cursor"));
	SetColLabelValue(static_cast<int>(Column::Difference), _T("Difference"));
	SetColLabelValue(static_cast<int>(Column::Visible), _T("Visible"));
	SetColLabelValue(static_cast<int>(Column::RightAxis), _T("Right Axis"));

	SetColLabelAlignment(wxALIGN_CENTER, wxALIGN_CENTER);
	SetDefaultCellAlignment(wxALIGN_CENTER, wxALIGN_CENTER);
	EnableDragRowSize(false);

	unsigned int i;
	for (i = 1; i < static_cast<unsigned int>(Column::Count); ++i)// Skip the name column
		AutoSizeColLabelSize(i);// TODO:  Memory leak here

	EndBatch();
}

//=============================================================================
// Class:			PlotListGrid
// Function:		CreateGridContextMenu
//
// Description:		Displays a context menu for the grid control.
//
// Input Arguments:
//		position	= const wxPoint& specifying the position to display the menu
//		row			= const unsigned int& specifying the row that was clicked
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::CreateGridContextMenu(const wxPoint &position, const unsigned int &row)
{
	std::unique_ptr<wxMenu> contextMenu(std::make_unique<wxMenu>());

	contextMenu->Append(idContextAddMathChannel, _T("Add Math Channel"));
	contextMenu->Append(idContextFRF, _T("Frequency Response"));
	//contextMenu->Append(idContextSetXData, _T("Use as X-Axis"));

	contextMenu->AppendSeparator();

	contextMenu->Append(idContextCreateSignal, _T("Create Signal"));// FIXME:  Eventually, maybe this can be integrated into the "Add Math Channel" dialog?

	if (row == 0 && mGuiInterface.GetCurrentFileFormat() == GuiInterface::FileFormat::Generic)
	{
		contextMenu->AppendSeparator();
		contextMenu->Append(idContextSetTimeUnits, _T("Set Time Units"));
		contextMenu->Append(idContextScaleXData, _T("Scale X-Data"));
	}
	else if (row > 0)
	{
		contextMenu->AppendSeparator();
		contextMenu->Append(idContextPlotDerivative, _T("Plot Derivative"));
		contextMenu->Append(idContextPlotIntegral, _T("Plot Integral"));
		contextMenu->Append(idContextPlotRMS, _T("Plot RMS"));
		contextMenu->Append(idContextPlotFFT, _T("Plot FFT"));
		contextMenu->Append(idContextTimeShift, _T("Plot Time-Shifted"));
		contextMenu->Append(idContextScaleXData, _T("Plot Time-Scaled"));
		contextMenu->Append(idContextUnwrap, _T("Unwrap"));
		contextMenu->Append(idContextWrap, _T("Wrap"));
		contextMenu->Append(idContextBitMask, _T("Plot Bit"));

		contextMenu->AppendSeparator();

		contextMenu->Append(idContextFilter, _T("Filter Curve"));
		contextMenu->Append(idContextFitCurve, _T("Fit Curve"));

		contextMenu->AppendSeparator();

		contextMenu->Append(idContextRemoveCurve, _T("Remove Curve"));
	}

	if (GetNumberRows() > 0)
	{
		contextMenu->AppendSeparator();
		contextMenu->Append(idContextHideAllCurves, _T("Hide All Curves"));
	}

	PopupMenu(contextMenu.get(), position);
}

//=============================================================================
// Class:			PlotListGrid
// Function:		AddDataRow
//
// Description:		Adds a row for the specified curve.
//
// Input Arguments:
//		curve	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::AddDataRow(const unsigned int& curve)
{
	const int row(GetNumberRows());
	assert(row == GetRow(curve));
	AppendRows();

	const unsigned int maxMarkerSize(5);

	SetCellRenderer(row, static_cast<int>(Column::Visible), new wxGridCellBoolRenderer);
	SetCellRenderer(row, static_cast<int>(Column::RightAxis), new wxGridCellBoolRenderer);
	SetCellEditor(row, static_cast<int>(Column::LineSize), new wxGridCellFloatEditor(1, 1));
	SetCellEditor(row, static_cast<int>(Column::MarkerSize), new wxGridCellNumberEditor(-1, maxMarkerSize));

	unsigned int i;
	for (i = 1; i < static_cast<unsigned int>(Column::Count); ++i)
		SetReadOnly(row, i, true);
	SetReadOnly(row, static_cast<int>(Column::LineSize), false);
	SetReadOnly(row, static_cast<int>(Column::MarkerSize), false);

	UpdateDataRow(curve);
}

//=============================================================================
// Class:			PlotListGrid
// Function:		UpdateDataRow
//
// Description:		Displays the name and style of the specified curve.
//
// Input Arguments:
//		curve	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::UpdateDataRow(const unsigned int& curve)
{
	const int row(GetRow(curve));
	const CurveStyle& style(GetModel()->GetStyle(curve));

	// Numbers are only replaced if the value is different, to preserve the
	// format of what the user typed
	double lineSize;
	if (!GetCellValue(row, static_cast<int>(Column::LineSize)).ToDouble(&lineSize) || lineSize != style.lineSize)
		SetCellValue(row, static_cast<int>(Column::LineSize), wxString::Format("%g", style.lineSize));

	long markerSize;
	if (!GetCellValue(row, static_cast<int>(Column::MarkerSize)).ToLong(&markerSize) || markerSize != style.markerSize)
		SetCellValue(row, static_cast<int>(Column::MarkerSize), wxString::Format("%i", style.markerSize));

	SetCellValue(row, static_cast<int>(Column::Name), GetModel()->GetName(curve));
	SetCellValue(row, static_cast<int>(Column::Visible), style.visible ? _T("1") : _T("0"));
	SetCellValue(row, static_cast<int>(Column::RightAxis), style.rightAxis ? _T("1") : _T("0"));

	const wxColour color(style.color.ToWxColor());
	if (GetCellBackgroundColour(row, static_cast<int>(Column::Color)) != color)
	{
		SetCellBackgroundColour(row, static_cast<int>(Column::Color), color);
		mRefreshPending = true;// Changing the color doesn't redraw the cell
	}
}

//=============================================================================
// Class:			PlotListGrid
// Function:		CurveAdded
//
// Description:		Adds a row for a new curve.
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
void PlotListGrid::CurveAdded(const unsigned int& index)
{
	BeginBatch();
	if (GetNumberRows() == 0)
		AddTimeRow();
	AddDataRow(index);
	EndBatch();
	mRowsAdded = true;
}

//=============================================================================
// Class:			PlotListGrid
// Function:		CurveRemoved
//
// Description:		Removes the row for a curve.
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
void PlotListGrid::CurveRemoved(const unsigned int& index)
{
	DeleteRows(GetRow(index));
	if (GetNumberRows() == 1)
		DeleteRows();
	mRowsRemoved = true;
}

//=============================================================================
// Class:			PlotListGrid
// Function:		CurveChanged
//
// Description:		Updates the row for a curve.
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
void PlotListGrid::CurveChanged(const unsigned int& index)
{
	UpdateDataRow(index);
}

//=============================================================================
// Class:			PlotListGrid
// Function:		AxesChanged
//
// Description:		Updates the label for the X data.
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
void PlotListGrid::AxesChanged()
{
	if (GetNumberRows() > 0)
		SetCellValue(0, static_cast<int>(Column::Name), GetModel()->GetXLabel());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		UpdateFinished
//
// Description:		Adjusts the layout after a group of changes.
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
void PlotListGrid::UpdateFinished()
{
	if (mRowsRemoved)
		AutoSizeColumns();

	if (mRowsAdded)
	{
		// Make room for the names, but don't shrink the column
		const int width(GetColSize(static_cast<int>(Column::Name)));
		AutoSizeColumn(static_cast<int>(Column::Name), false);
		if (GetColSize(static_cast<int>(Column::Name)) < width)
			SetColSize(static_cast<int>(Column::Name), width);
		Scroll(-1, GetNumberRows());
	}

	if (mRefreshPending)
		Refresh();

	mRowsAdded = false;
	mRowsRemoved = false;
	mRefreshPending = false;
}

//=============================================================================
// Class:			PlotListGrid
// Function:		UpdateCursorValues
//
// Description:		Displays the values of the curves at the cursors.
//
// Input Arguments:
//		leftVisible		= const bool&
//		rightVisible	= const bool&
//		leftValue		= const double&
//		rightValue		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::UpdateCursorValues(const bool& leftVisible, const bool& rightVisible,
	const double& leftValue, const double& rightValue)
{
	if (!GetModel() || (!leftVisible && !rightVisible && !mCursorValuesShown))
		return;
	mCursorValuesShown = leftVisible || rightVisible;

	// TODO:  This would be nicer with smart precision so we show enough digits but not too many
	// For each curve, update the cursor values
	bool showXDifference(false);
	for (int row = 1; row < GetNumberRows(); ++row)
	{
		UpdateSingleCursorValue(row, leftValue, Column::LeftCursor, leftVisible);
		UpdateSingleCursorValue(row, rightValue, Column::RightCursor, rightVisible);

		if (leftVisible && rightVisible)
		{
			const Dataset2D& data(GetModel()->GetData(GetCurve(row)));
			double left, right;
			if (data.GetYAt(leftValue, left) && data.GetYAt(rightValue, right))
			{
				SetCellValue(row, static_cast<int>(Column::Difference), wxString::Format("%f", right - left));
				showXDifference = true;
			}
			else
				SetCellValue(row, static_cast<int>(Column::Difference), wxEmptyString);
		}
	}

	if (showXDifference)
		SetCellValue(0, static_cast<int>(Column::Difference), wxString::Format("%f", rightValue - leftValue));
}

//=============================================================================
// Class:			PlotListGrid
// Function:		UpdateSingleCursorValue
//
// Description:		Displays the value of one curve at one cursor.
//
// Input Arguments:
//		row			= const int&
//		value		= const double&
//		column		= const Column&
//		isVisible	= const bool&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::UpdateSingleCursorValue(const int& row, const double& value,
	const Column& column, const bool& isVisible)
{
	if (isVisible)
	{
		SetCellValue(0, static_cast<int>(column), wxString::Format("%f", value));

		bool exact;
		double valueOut;
		if (GetModel()->GetData(GetCurve(row)).GetYAt(value, valueOut, &exact))
		{
			if (exact)
				SetCellValue(row, static_cast<int>(column), _T("*") + wxString::Format("%f", valueOut));
			else
				SetCellValue(row, static_cast<int>(column), wxString::Format("%f", valueOut));
		}
		else
			SetCellValue(row, static_cast<int>(column), wxEmptyString);
	}
	else
	{
		SetCellValue(0, static_cast<int>(column), wxEmptyString);
		SetCellValue(row, static_cast<int>(column), wxEmptyString);

		// The difference column only exists if both cursors are visible
		SetCellValue(0, static_cast<int>(Column::Difference), wxEmptyString);
		SetCellValue(row, static_cast<int>(Column::Difference), wxEmptyString);
	}
}

//=============================================================================
// Class:			PlotListGrid
// Function:		GridRightClickEvent
//
// Description:		Handles right-click events on the grid control.  Displays
//					context menu.
//
// Input Arguments:
//		event	= wxGridEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::GridRightClickEvent(wxGridEvent &event)
{
	if (GetSelectedRows().Count() == 0 ||
		!ItemIsInArray(GetSelectedRows(), event.GetRow()))
		SelectRow(event.GetRow());

	CreateGridContextMenu(event.GetPosition(), event.GetRow());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		GridDoubleClickEvent
//
// Description:		Handles double click event for the grid control.  If the
//					click occurs on the color box, display the color dialog.
//
// Input Arguments:
//		event	= wxGridEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::GridDoubleClickEvent(wxGridEvent &event)
{
	// No color for Time
	int row = event.GetRow();
	if (row == 0)
		return;

	if (event.GetCol() != static_cast<int>(Column::Color))
	{
		event.Skip();
		return;
	}

	wxColourData colorData;
	colorData.SetColour(GetCellBackgroundColour(row, static_cast<int>(Column::Color)));

	wxColourDialog dialog(this, &colorData);
	dialog.CenterOnParent();
	dialog.SetTitle(_T("Choose Line Color"));
	if (dialog.ShowModal() == wxID_OK)
	{
		CurveStyle style(GetModel()->GetStyle(GetCurve(row)));
		style.color = Color(dialog.GetColourData().GetColour());
		GetModel()->SetStyle(GetCurve(row), style);
	}
}

//=============================================================================
// Class:			PlotListGrid
// Function:		GridLeftClickEvent
//
// Description:		Handles grid cell change events (for boolean controls).
//
// Input Arguments:
//		event	= wxGridEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::GridLeftClickEvent(wxGridEvent &event)
{
	const int row(event.GetRow());

	// This stuff may be necessary after bug is fixed with wxGrid::GetSelectedRows()?
	// See ButtonRemoveCurveClickedEvent() for details
	//SetSelectionMode(wxGrid::wxGridSelectRows);
	//SelectRow(row, event.ControlDown());

	// Skip to handle row selection (with SHIFT and CTRL) and also boolean column click handlers
	event.Skip();

	// Was this click in one of the boolean columns and not in the time row?
	if (row == 0 ||
		(event.GetCol() != static_cast<int>(Column::Visible) &&
		event.GetCol() != static_cast<int>(Column::RightAxis)))
		return;

	CurveStyle style(GetModel()->GetStyle(GetCurve(row)));
	if (event.GetCol() == static_cast<int>(Column::Visible))
		style.visible = !style.visible;
	else
		style.rightAxis = !style.rightAxis;

	GuiInterface::ScopedUpdate update(mGuiInterface);
	GetModel()->SetStyle(GetCurve(row), style);
	mGuiInterface.ShowAppropriateXLabel();
}

//=============================================================================
// Class:			PlotListGrid
// Function:		GridLeftClickEvent
//
// Description:		Handles grid cell change events (for text controls).
//
// Input Arguments:
//		event	= wxGridEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::GridCellChangeEvent(wxGridEvent &event)
{
	const int row(event.GetRow());
	if (row == 0)
	{
		event.Skip();
		return;
	}

	const unsigned int curve(GetCurve(row));
	const wxString value(GetCellValue(row, event.GetCol()));
	CurveStyle style(GetModel()->GetStyle(curve));

	// If the text isn't a number, the previous value is displayed again
	if (event.GetCol() == static_cast<int>(Column::LineSize))
	{
		double lineSize;
		if (value.ToDouble(&lineSize))
			style.lineSize = lineSize;
		GetModel()->SetStyle(curve, style);
	}
	else if (event.GetCol() == static_cast<int>(Column::MarkerSize))
	{
		long markerSize;
		if (value.ToLong(&markerSize))
			style.markerSize = static_cast<int>(markerSize);
		GetModel()->SetStyle(curve, style);
	}
	else
	{
		event.Skip();
		if (event.GetCol() == static_cast<int>(Column::Name))
			GetModel()->SetName(curve, value);
	}
}

//=============================================================================
// Class:			PlotListGrid
// Function:		GridLabelRightClickEvent
//
// Description:		Handles right-click events in blank areas of grid control.
//
// Input Arguments:
//		event	= wxGridEvent&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::GridLabelRightClickEvent(wxGridEvent &event)
{
	std::unique_ptr<wxMenu> contextMenu(std::make_unique<wxMenu>());

	contextMenu->Append(idContextCreateSignal, _T("Create Signal"));

	if (GetNumberRows() > 0)
		contextMenu->Append(idContextHideAllCurves, _T("Hide All Curves"));

	PopupMenu(contextMenu.get(), event.GetPosition());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextAddMathChannelEvent
//
// Description:		Adds a user-defined math channel to the plot.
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
void PlotListGrid::ContextAddMathChannelEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.DisplayMathChannelDialog(wxString::Format("[%i]", GetSelectedRows()[0]));
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextFRFEvent
//
// Description:		Event handler for context menu transfer function events.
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
void PlotListGrid::ContextFRFEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.GenerateFRF();
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextCreateSignalEvent
//
// Description:		Displays dialog for creating various signals.
//
// Input Arguments:
//		event	= wxCommandEvent& (unused)
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::ContextCreateSignalEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.CreateSignal();
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextSetTimeUnitsEvent
//
// Description:		Available for the user to clarify the time units when we
//					are unable to determine them easily from the input file.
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
void PlotListGrid::ContextSetTimeUnitsEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.SetTimeUnits();
}
//=============================================================================
// Class:			PlotListGrid
// Function:		ContextScaleXDataEvent
//
// Description:		Scales the X-data by the specified factor.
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
void PlotListGrid::ContextScaleXDataEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.ScaleXData(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextPlotDerivativeEvent
//
// Description:		Adds a curve showing the derivative of the selected grid
//					row to the plot.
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
void PlotListGrid::ContextPlotDerivativeEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.PlotDerivative(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextPlotIntegralEvent
//
// Description:		Adds a curve showing the integral of the selected grid
//					row to the plot.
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
void PlotListGrid::ContextPlotIntegralEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.PlotIntegral(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextPlotRMSEvent
//
// Description:		Adds a curve showing the RMS of the selected grid
//					row to the plot.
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
void PlotListGrid::ContextPlotRMSEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.PlotRMS(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextPlotFFTEvent
//
// Description:		Adds a curve showing the FFT of the selected grid
//					row to the plot.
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
void PlotListGrid::ContextPlotFFTEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.PlotFFT(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextUnwrapEvent
//
// Description:		Adds a curve showing the unwrapped version of the selected
//					grid row to the plot.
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
void PlotListGrid::ContextUnwrapEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.UnwrapData(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextWrapEvent
//
// Description:		Adds a curve showing the wrapped version of the selected
//					grid row to the plot.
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
void PlotListGrid::ContextWrapEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.WrapData(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextRemoveCurveEvent
//
// Description:		Removes the curve from the list.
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
void PlotListGrid::ContextRemoveCurveEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.RemoveCurves(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextHideAllCurvesEvent
//
// Description:		Turns visibility off for all curves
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
void PlotListGrid::ContextHideAllCurvesEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.HideAllCurves();
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextBitMaskEvent
//
// Description:		Creates bit mask for the specified curve.
//
// Input Arguments:
//		event	= wxCommandEvent& (unused)
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::ContextBitMaskEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.BitMask(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextTimeShiftEvent
//
// Description:		Adds a new curve equivalent to the selected curve shifted
//					by the specified amount.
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
void PlotListGrid::ContextTimeShiftEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.TimeShift(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextFilterEvent
//
// Description:		Displays a dialog allowing the user to specify the filter,
//					and adds the filtered curve to the plot.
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
void PlotListGrid::ContextFilterEvent(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.FilterCurves(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ContextFitCurve
//
// Description:		Fits a curve to the dataset selected in the grid control.
//					User is asked to specify the order of the fit.
//
// Input Arguments:
//		event	= wxCommandEvent& (unused)
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotListGrid::ContextFitCurve(wxCommandEvent& WXUNUSED(event))
{
	mGuiInterface.FitCurves(GetSelectedRows());
}

//=============================================================================
// Class:			PlotListGrid
// Function:		AddTimeRow
//
// Description:		Adds the row for the X data (always the first row).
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
void PlotListGrid::AddTimeRow()
{
	AppendRows();
	SetCellValue(0, static_cast<int>(Column::Name), GetModel()->GetXLabel());

	unsigned int i;
	for (i = 0; i < static_cast<unsigned int>(Column::Count); ++i)
		SetReadOnly(0, i, true);
}

//=============================================================================
// Class:			PlotListGrid
// Function:		ItemIsInArray
//
// Description:		Checks to see if the specified value is contained in the
//					referenced array.
//
// Input Arguments:
//		a		= const wxArrayInt&
//		item	= const int&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if item is in the array, false otherwise
//
//=============================================================================
bool PlotListGrid::ItemIsInArray(const wxArrayInt& a, const int& item)
{
	for (const auto& i : a)
	{
		if (i == item)
			return true;
	}

	return false;
}

}// namespace LibPlot2D
