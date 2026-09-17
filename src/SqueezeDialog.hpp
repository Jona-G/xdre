#ifndef __SQUEEZEDIALOG_HPP
#define __SQUEEZEDIALOG_HPP

#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <vector>
#include "xdre.hpp"

class SqueezeDialog : public wxDialog {
public:
    SqueezeDialog(wxWindow* parent, wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize);
    virtual ~SqueezeDialog();

    wxPanel* panel;
    wxPanel* mapCanvas;
    
    wxTextCtrl *baseXInput, *baseYInput, *coordStepInput, *maxOffsetInput;
    wxTextCtrl *targetBoundInput, *angleInput, *ticsInput;
    wxChoice *targetAxisChoice, *targetCondChoice;
    wxChoice *momXDirChoice, *momYDirChoice;
    wxCheckBox *allowTurboToggle;
    
    wxButton *scanButton, *abortButton, *closeButton;
    wxTextCtrl *resultsOutput;

private:
    void OnScanClick(wxCommandEvent& event);
    void OnAbortClick(wxCommandEvent& event);
    void OnCloseClick(wxCommandEvent& event);
    
    // Live UI Interaction Hook
    void OnInputChange(wxCommandEvent& event);
    void UpdateDrawVars();

    // Canvas Events
    void OnPaintCanvas(wxPaintEvent& event);
    void DrawMap(wxDC& dc, int cw, int ch);
    void OnMouseWheel(wxMouseEvent& event);
    void OnMouseLeftDown(wxMouseEvent& event);
    void OnMouseLeftUp(wxMouseEvent& event);
    void OnMouseMove(wxMouseEvent& event);

    bool abortScan {false};

    double drawBaseX {1264.0};
    double drawBaseY {-3800.0};
    double drawMaxOffset {1.0};
    double drawTargetBound {1216.0};
    int drawAxis {0};
    int drawCond {-1};
    int drawMomDirX {-1};
    int drawMomDirY {0};
    
    bool hasResult {false};
    xdre::GlideSolution lastResult;
    std::vector<xdre::LineDefCoords> lastMapLines;

    // Viewport controls
    double zoom {1.0};
    double panX {0.0};
    double panY {0.0};
    bool isDragging {false};
    int lastMouseX {0};
    int lastMouseY {0};

    DECLARE_EVENT_TABLE()
};

#endif // __SQUEEZEDIALOG_HPP