/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  main.cpp
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Runs the tests.  Pass part of a test name to run only matching tests.

// Local headers
#include "plotFixture.h"
#include "testFramework.h"

// wxWidgets headers
#include <wx/wx.h>
#include <wx/evtloop.h>

class TestApp : public wxApp
{
public:
	bool OnInit() override
	{
		wxSetAssertHandler([](const wxString& file, int line, const wxString& function,
			const wxString& condition, const wxString& message)
		{
			TestRegistry::Get().Fail(("assertion failed in " + function + ": " + condition
				+ " " + message).ToStdString(), file.ToStdString().c_str(), line);
		});
#ifdef _MSC_VER
		_set_error_mode(_OUT_TO_STDERR);
		_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
		DialogAnswers::Install();// Nobody is there to close them
		wxInitAllImageHandlers();
		SetExitOnFrameDelete(false);
		return true;
	}

	// Tests process events when required, which only works if a loop is active
	int OnRun() override
	{
		wxEventLoop loop;
		wxEventLoopActivator activator(&loop);
		return TestRegistry::Get().Run(argc > 1 ? wxString(argv[1]).ToStdString() : std::string());
	}
};

wxIMPLEMENT_APP_CONSOLE(TestApp);
