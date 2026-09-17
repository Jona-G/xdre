#ifndef __GRIDSCANNERDIALOG_HPP
#define __GRIDSCANNERDIALOG_HPP

#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/stattext.h>
#include <wx/textctrl.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <vector>
#include "xdre.hpp"

class GridScannerDialog : public wxDialog {
public:
    GridScannerDialog(wxWindow* parent, wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize);
    virtual ~GridScannerDialog();

    wxPanel* panel;
    wxStaticText *startXText, *endXText, *startYText, *endYText, *stepText;
    wxTextCtrl *startXInput, *endXInput, *startYInput, *endYInput, *stepInput;
    wxCheckBox *stopOnFirstToggle;
    wxButton *scanButton, *abortButton, *saveImageButton, *closeButton;
    wxTextCtrl *resultsOutput;
    wxPanel *mapCanvas;

private:
    void OnScanClick(wxCommandEvent& event);
    void OnAbortClick(wxCommandEvent& event);
    void OnSaveImageClick(wxCommandEvent& event);
    void OnCloseClick(wxCommandEvent& event);
    
    // Canvas events
    void OnPaintCanvas(wxPaintEvent& event);
    void OnMouseWheel(wxMouseEvent& event);
    void OnMouseLeftDown(wxMouseEvent& event);
    void OnMouseLeftUp(wxMouseEvent& event);
    void OnMouseMove(wxMouseEvent& event);

    // Extracted drawing logic so it can be rendered to screen OR to a file
    void DrawMap(wxDC& dc, int cw, int ch);

    bool abortScan {false};
    bool hasData {false};
    double scanMinX {0}, scanMaxX {0}, scanMinY {0}, scanMaxY {0};
    
    // Viewport controls
    double zoom {1.0};
    double panX {0.0};
    double panY {0.0};
    bool isDragging {false};
    int lastMouseX {0};
    int lastMouseY {0};

    std::vector<std::pair<double, double>> lastScanResults;
    std::vector<xdre::LineDefCoords> lastMapLines;

    DECLARE_EVENT_TABLE()
};

#endif // __GRIDSCANNERDIALOG_HPP