/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotFixture.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Window containing a plot (and optionally a grid) for use by the tests.

// Local headers
#include "plotFixture.h"

// wxWidgets headers
#include <wx/filedlg.h>
#include <wx/modalhook.h>
#include <wx/splitter.h>
#include <wx/textdlg.h>

// Standard C++ headers
#include <cstdlib>

using namespace LibPlot2D;

wxString DialogAnswers::fileName;
wxString DialogAnswers::text;
bool DialogAnswers::acceptOthers(false);
wxArrayString DialogAnswers::messages;

void DialogAnswers::Reset()
{
	fileName.Clear();
	text.Clear();
	acceptOthers = false;
	messages.Clear();
}

class DialogHook : public wxModalDialogHook
{
protected:
	int Enter(wxDialog* dialog) override
	{
		if (auto fileDialog = dynamic_cast<wxFileDialog*>(dialog))
		{
			if (DialogAnswers::fileName.IsEmpty())
				return wxID_CANCEL;
			fileDialog->SetPath(DialogAnswers::fileName);
			return wxID_OK;
		}

		if (auto textDialog = dynamic_cast<wxTextEntryDialog*>(dialog))
		{
			if (DialogAnswers::text.IsEmpty())
				return wxID_CANCEL;
			textDialog->SetValue(DialogAnswers::text);
			return wxID_OK;
		}

		if (auto messageDialog = dynamic_cast<wxMessageDialogBase*>(dialog))
		{
			DialogAnswers::messages.Add(messageDialog->GetMessage());
			return wxID_CANCEL;
		}

		if (!DialogAnswers::acceptOthers)
			return wxID_CANCEL;

		// Choose a different item from each list
		int item(0);
		for (auto& child : dialog->GetChildren())
		{
			if (auto list = dynamic_cast<wxListBox*>(child))
				list->SetSelection(item++);
		}
		return dialog->Validate() && dialog->TransferDataFromWindow() ? wxID_OK : wxID_CANCEL;
	}
};

void DialogAnswers::Install()
{
	static DialogHook hook;
	static bool registered(false);
	if (!registered)
		hook.Register();
	registered = true;
}

PlotFixture::PlotFixture(const bool& withGrid)
{
	DialogAnswers::Install();
	DialogAnswers::Reset();

	frame = new wxFrame(nullptr, wxID_ANY, _T("LibPlot2D Tests"), wxPoint(40, 40), wxSize(1000, 750));
	gui = std::make_unique<GuiInterface>(frame);

	auto splitter(new wxSplitterWindow(frame));
	wxWindow* lower;
	if (withGrid)
		lower = grid = new PlotListGrid(*gui, splitter);
	else
		lower = new wxPanel(splitter);

	wxGLAttributes attributes;
	attributes.PlatformDefaults().RGBA().DoubleBuffer().SampleBuffers(1).Samplers(4).Stencil(1).EndList();
	renderer = new PlotRenderer(*gui, *splitter, wxID_ANY, attributes);
	renderer->SetMajorGridOn();
	renderer->SetRenderedEventOn();
	frame->Bind(RENDERED_EVENT, [this](wxCommandEvent&) { ++renderCount; });

	splitter->SplitHorizontally(renderer, lower, 500);
	frame->Show();
	ProcessEvents();
}

PlotFixture::~PlotFixture()
{
	delete frame;
}

void PlotFixture::AddLine(const wxString& name, const double& x1, const double& y1,
	const double& x2, const double& y2)
{
	gui->AddCurve(MakeDataset({ x1, x2 }, { y1, y2 }), name);
}

void PlotFixture::Resize(const int& width, const int& height)
{
	frame->SetSize(width, height);
	ProcessEvents();
}

void PlotFixture::ProcessEvents()
{
	for (int i = 0; i < 3; ++i)
	{
		wxYield();
		wxMilliSleep(5);
	}
}

wxImage PlotFixture::GetImage()
{
	// Axis limits are rounded while drawing, so the first render may change them
	for (int i = 0; i < 2; ++i)
	{
		renderer->UpdateDisplay();
		renderer->Update();
	}
	return renderer->GetImage();
}

wxString PlotFixture::GetCell(const unsigned int& curve, const PlotListGrid::Column& column) const
{
	return grid->GetCellValue(curve + 1, static_cast<int>(column));
}

void PlotFixture::EditCell(const unsigned int& curve, const PlotListGrid::Column& column, const wxString& value)
{
	grid->SetCellValue(curve + 1, static_cast<int>(column), value);
	wxGridEvent event(grid->GetId(), wxEVT_GRID_CELL_CHANGED, grid, curve + 1, static_cast<int>(column));
	grid->GetEventHandler()->ProcessEvent(event);
}

void PlotFixture::ClickCell(const unsigned int& curve, const PlotListGrid::Column& column)
{
	wxGridEvent event(grid->GetId(), wxEVT_GRID_CELL_LEFT_CLICK, grid, curve + 1, static_cast<int>(column));
	grid->GetEventHandler()->ProcessEvent(event);
}

wxArrayInt PlotFixture::Rows(const unsigned int& curve)
{
	wxArrayInt rows;
	rows.Add(curve + 1);
	return rows;
}

std::unique_ptr<Dataset2D> MakeDataset(const std::vector<double>& x, const std::vector<double>& y)
{
	auto data(std::make_unique<Dataset2D>(x.size()));
	data->GetX() = x;
	data->GetY() = y;
	return data;
}

int CountPixels(const wxImage& image, const Color& color)
{
	const wxColour target(color.ToWxColor());
	int count(0);
	for (int y = 0; y < image.GetHeight(); ++y)
	{
		for (int x = 0; x < image.GetWidth(); ++x)
		{
			if (std::abs(image.GetRed(x, y) - target.Red()) < 12 &&
				std::abs(image.GetGreen(x, y) - target.Green()) < 12 &&
				std::abs(image.GetBlue(x, y) - target.Blue()) < 12)
				++count;
		}
	}
	return count;
}
