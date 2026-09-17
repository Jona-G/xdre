#include "SqueezeDialog.hpp"
#include <wx/valnum.h>
#include <wx/msgdlg.h>
#include <wx/dcclient.h>
#include <algorithm>

BEGIN_EVENT_TABLE(SqueezeDialog, wxDialog)
END_EVENT_TABLE()

SqueezeDialog::SqueezeDialog(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size) {
    wxDialog::Create(parent, wxID_ANY, "Glide / Squeeze Analyzer", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    
    // Expanded window to fit the real-time map
    SetClientSize(wxSize(900, 480));
    SetMinSize(wxSize(900, 480));

    panel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(900, 480), wxTAB_TRAVERSAL);

    // Fetch geometry for the visualizer
    lastMapLines = xdre::getMapLines();

    // --- UI Controls ---
    new wxStaticText(panel, wxID_ANY, "Base Stuck X", wxPoint(16, 16));
    baseXInput = new wxTextCtrl(panel, wxID_ANY, "1264.0", wxPoint(100, 14), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Base Stuck Y", wxPoint(16, 46));
    baseYInput = new wxTextCtrl(panel, wxID_ANY, "-3800.0", wxPoint(100, 44), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Coord Step", wxPoint(16, 76));
    coordStepInput = new wxTextCtrl(panel, wxID_ANY, "0.03125", wxPoint(100, 74), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Max Offset", wxPoint(16, 106));
    maxOffsetInput = new wxTextCtrl(panel, wxID_ANY, "1.0", wxPoint(100, 104), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Target Bound", wxPoint(180, 16));
    targetBoundInput = new wxTextCtrl(panel, wxID_ANY, "1216.0", wxPoint(280, 14), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Axis", wxPoint(180, 46));
    targetAxisChoice = new wxChoice(panel, wxID_ANY, wxPoint(280, 44), wxSize(60, 21), wxArrayString{"X", "Y"});
    targetAxisChoice->SetSelection(0);

    new wxStaticText(panel, wxID_ANY, "Condition", wxPoint(180, 76));
    targetCondChoice = new wxChoice(panel, wxID_ANY, wxPoint(280, 74), wxSize(60, 21), wxArrayString{"<", ">"});
    targetCondChoice->SetSelection(0);

    new wxStaticText(panel, wxID_ANY, "Angle (Deg)", wxPoint(180, 106));
    angleInput = new wxTextCtrl(panel, wxID_ANY, "180", wxPoint(280, 104), wxSize(60, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    new wxStaticText(panel, wxID_ANY, "Mom X Dir", wxPoint(360, 16));
    momXDirChoice = new wxChoice(panel, wxID_ANY, wxPoint(420, 14), wxSize(50, 21), wxArrayString{"-1", "0", "1"});
    momXDirChoice->SetSelection(0);

    new wxStaticText(panel, wxID_ANY, "Mom Y Dir", wxPoint(360, 46));
    momYDirChoice = new wxChoice(panel, wxID_ANY, wxPoint(420, 44), wxSize(50, 21), wxArrayString{"-1", "0", "1"});
    momYDirChoice->SetSelection(1);

    new wxStaticText(panel, wxID_ANY, "Tics", wxPoint(360, 76));
    ticsInput = new wxTextCtrl(panel, wxID_ANY, "4", wxPoint(420, 74), wxSize(50, 21), wxTE_RIGHT, wxIntegerValidator<unsigned int>());

    allowTurboToggle = new wxCheckBox(panel, wxID_ANY, "Allow Turbo (127)", wxPoint(360, 106));
    allowTurboToggle->SetValue(false);

    // --- Buttons & Output ---
    scanButton = new wxButton(panel, wxID_ANY, "Find Escape!", wxPoint(16, 140), wxSize(100, 30));
    scanButton->Bind(wxEVT_BUTTON, &SqueezeDialog::OnScanClick, this);

    abortButton = new wxButton(panel, wxID_ANY, "Abort", wxPoint(125, 140), wxSize(60, 30));
    abortButton->Disable();
    abortButton->Bind(wxEVT_BUTTON, &SqueezeDialog::OnAbortClick, this);

    closeButton = new wxButton(panel, wxID_ANY, "Close", wxPoint(410, 140), wxSize(60, 30));
    closeButton->Bind(wxEVT_BUTTON, &SqueezeDialog::OnCloseClick, this);

    resultsOutput = new wxTextCtrl(panel, wxID_ANY, "Ready to calculate isolated physics.\n", wxPoint(16, 180), wxSize(454, 250), wxTE_MULTILINE | wxTE_READONLY);

    // --- Map Canvas ---
    mapCanvas = new wxPanel(panel, wxID_ANY, wxPoint(500, 14), wxSize(380, 416), wxBORDER_SUNKEN);
    mapCanvas->SetBackgroundStyle(wxBG_STYLE_PAINT);
    mapCanvas->SetCursor(wxCursor(wxCURSOR_CROSS));
    
    mapCanvas->Bind(wxEVT_PAINT, &SqueezeDialog::OnPaintCanvas, this);
    mapCanvas->Bind(wxEVT_MOUSEWHEEL, &SqueezeDialog::OnMouseWheel, this);
    mapCanvas->Bind(wxEVT_LEFT_DOWN, &SqueezeDialog::OnMouseLeftDown, this);
    mapCanvas->Bind(wxEVT_LEFT_UP, &SqueezeDialog::OnMouseLeftUp, this);
    mapCanvas->Bind(wxEVT_MOTION, &SqueezeDialog::OnMouseMove, this);

    // --- Real-time Visualization Hooks ---
    auto updateHook = [&](wxCommandEvent& e) { OnInputChange(e); };
    baseXInput->Bind(wxEVT_COMMAND_TEXT_UPDATED, updateHook);
    baseYInput->Bind(wxEVT_COMMAND_TEXT_UPDATED, updateHook);
    maxOffsetInput->Bind(wxEVT_COMMAND_TEXT_UPDATED, updateHook);
    targetBoundInput->Bind(wxEVT_COMMAND_TEXT_UPDATED, updateHook);
    targetAxisChoice->Bind(wxEVT_CHOICE, updateHook);
    targetCondChoice->Bind(wxEVT_CHOICE, updateHook);
    momXDirChoice->Bind(wxEVT_CHOICE, updateHook);
    momYDirChoice->Bind(wxEVT_CHOICE, updateHook);
}

SqueezeDialog::~SqueezeDialog() {}

void SqueezeDialog::UpdateDrawVars() {
    double temp;
    if (baseXInput->GetValue().ToDouble(&temp)) drawBaseX = temp;
    if (baseYInput->GetValue().ToDouble(&temp)) drawBaseY = temp;
    if (maxOffsetInput->GetValue().ToDouble(&temp)) drawMaxOffset = temp;
    if (targetBoundInput->GetValue().ToDouble(&temp)) drawTargetBound = temp;
    
    drawAxis = targetAxisChoice->GetSelection();
    drawCond = (targetCondChoice->GetSelection() == 0) ? -1 : 1;
    drawMomDirX = momXDirChoice->GetSelection() - 1;
    drawMomDirY = momYDirChoice->GetSelection() - 1;
}

void SqueezeDialog::OnInputChange(wxCommandEvent& event) {
    UpdateDrawVars();
    mapCanvas->Refresh();
}

void SqueezeDialog::OnAbortClick(wxCommandEvent& event) {
    abortScan = true;
    abortButton->Disable();
    resultsOutput->AppendText("\nAborting... please wait.");
}

void SqueezeDialog::OnCloseClick(wxCommandEvent& event) {
    abortScan = true;
    Close();
}

void SqueezeDialog::OnScanClick(wxCommandEvent& event) {
    UpdateDrawVars(); // Ensure canvas matches exact inputs
    double coordStep, angle;
    long tics;

    if (!coordStepInput->GetValue().ToDouble(&coordStep) || !angleInput->GetValue().ToDouble(&angle) || !ticsInput->GetValue().ToLong(&tics)) {
        wxMessageBox("Invalid parameters.", "Error", wxOK | wxICON_ERROR);
        return;
    }

    abortScan = false;
    hasResult = false;
    mapCanvas->Refresh();

    scanButton->Disable();
    abortButton->Enable();
    resultsOutput->SetValue("Injecting isolated ghost physics...\n");
    
    auto progressCb = [&](size_t checks) {
        resultsOutput->SetValue(wxString::Format("Simulated %zu ghost trajectories...", checks));
        wxYield(); 
    };

    lastResult = xdre::findLeastMomentumEscape(drawBaseX, drawBaseY, drawMaxOffset, coordStep, drawTargetBound, drawAxis, drawCond, angle, drawMomDirX, drawMomDirY, tics, allowTurboToggle->GetValue(), abortScan, progressCb);

    resultsOutput->Clear();
    if (abortScan) {
        resultsOutput->AppendText("Scan aborted.\n");
    } else if (!lastResult.found) {
        resultsOutput->AppendText("NO ESCAPE FOUND.\n\nEven with 50 units/tic momentum across all coordinates in the search area, the player cannot breach the target boundary.");
    } else {
        hasResult = true;
        resultsOutput->AppendText("====== SUCCESSFUL ESCAPE FOUND ======\n\n");
        resultsOutput->AppendText(wxString::Format("Sub-Pixel Start Position:\n  X: %.5f\n  Y: %.5f\n\n", lastResult.start_x, lastResult.start_y));
        resultsOutput->AppendText(wxString::Format("Minimum Required Momentum:\n  X-Mom: %.4f\n  Y-Mom: %.4f\n\n", lastResult.req_momx, lastResult.req_momy));
        resultsOutput->AppendText(wxString::Format("Optimal Input Commands:\n  Run (MF/MB): %d\n  Strafe (SL/SR): %d\n\n", lastResult.run_cmd, lastResult.strafe_cmd));
        resultsOutput->AppendText(wxString::Format("Final Resting Coordinate:\n  X: %.5f\n  Y: %.5f", lastResult.final_x, lastResult.final_y));
    }

    mapCanvas->Refresh();
    scanButton->Enable();
    abortButton->Disable();
}

// --- Map Canvas Interactions & Drawing ---

void SqueezeDialog::OnMouseWheel(wxMouseEvent& event) {
    if (event.GetWheelRotation() > 0) zoom *= 1.25;
    else zoom /= 1.25;
    mapCanvas->Refresh();
}

void SqueezeDialog::OnMouseLeftDown(wxMouseEvent& event) {
    isDragging = true;
    lastMouseX = event.GetX();
    lastMouseY = event.GetY();
    mapCanvas->CaptureMouse();
}

void SqueezeDialog::OnMouseLeftUp(wxMouseEvent& event) {
    if (isDragging) {
        isDragging = false;
        if (mapCanvas->HasCapture()) mapCanvas->ReleaseMouse();
    }
}

void SqueezeDialog::OnMouseMove(wxMouseEvent& event) {
    if (isDragging && event.Dragging() && event.LeftIsDown()) {
        panX += (event.GetX() - lastMouseX);
        panY += (event.GetY() - lastMouseY);
        lastMouseX = event.GetX();
        lastMouseY = event.GetY();
        mapCanvas->Refresh();
    }
}

void SqueezeDialog::OnPaintCanvas(wxPaintEvent& event) {
    wxPaintDC dc(mapCanvas);
    dc.SetBackground(*wxBLACK_BRUSH);
    dc.Clear();

    int cw, ch;
    mapCanvas->GetClientSize(&cw, &ch);

    double margin = 128.0; 
    double size = margin * 2.0;

    double baseScaleX = cw / size;
    double baseScaleY = ch / size;

    // Center on the dynamic Base X/Y
    auto toScreenX = [&](double wx) { return (cw / 2.0) + ((wx - drawBaseX) * baseScaleX * zoom) + panX; };
    auto toScreenY = [&](double wy) { return (ch / 2.0) - ((wy - drawBaseY) * baseScaleY * zoom) + panY; }; 

    // 1. Draw Map Linedefs (Grey)
    dc.SetPen(wxPen(wxColour(120, 120, 120), 1));
    for (const auto& line : lastMapLines) {
        dc.DrawLine(toScreenX(line.x1), toScreenY(line.y1), toScreenX(line.x2), toScreenY(line.y2));
    }

    // 2. Draw Search Box (Blue Dotted)
    dc.SetPen(wxPen(wxColour(0, 100, 255), 1, wxPENSTYLE_DOT));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    double rectX = toScreenX(drawBaseX - drawMaxOffset);
    double rectY = toScreenY(drawBaseY + drawMaxOffset); 
    double rectW = (drawMaxOffset * 2) * baseScaleX * zoom;
    double rectH = (drawMaxOffset * 2) * baseScaleY * zoom;
    dc.DrawRectangle(rectX, rectY, rectW, rectH);

    // 3. Draw Target Boundary Line (Red Dashed)
    dc.SetPen(wxPen(*wxRED, 2, wxPENSTYLE_LONG_DASH));
    if (drawAxis == 0) { // X Axis
        double sX = toScreenX(drawTargetBound);
        dc.DrawLine(sX, 0, sX, ch);
        
        // Direction Indicators
        double indDir = (drawCond < 0) ? -15 : 15;
        dc.DrawLine(sX, ch/2, sX + indDir, (ch/2) - 8);
        dc.DrawLine(sX, ch/2, sX + indDir, (ch/2) + 8);
    } else { // Y Axis
        double sY = toScreenY(drawTargetBound);
        dc.DrawLine(0, sY, cw, sY);
        
        // Direction Indicators (Visual Y is inverted)
        double indDir = (drawCond < 0) ? 15 : -15; 
        dc.DrawLine(cw/2, sY, (cw/2) - 8, sY + indDir);
        dc.DrawLine(cw/2, sY, (cw/2) + 8, sY + indDir);
    }

    // 4. Draw Momentum Direction Vector (Yellow Arrow)
    if (drawMomDirX != 0 || drawMomDirY != 0) {
        dc.SetPen(wxPen(*wxYELLOW, 2));
        double len = 16.0; 
        double ex = drawBaseX + (drawMomDirX * len);
        double ey = drawBaseY + (drawMomDirY * len);
        dc.DrawLine(toScreenX(drawBaseX), toScreenY(drawBaseY), toScreenX(ex), toScreenY(ey));
    }

    // 5. Draw Result Path (Green -> Cyan)
    if (hasResult && lastResult.found) {
        dc.SetPen(wxPen(*wxCYAN, 2)); 
        dc.DrawLine(toScreenX(lastResult.start_x), toScreenY(lastResult.start_y), toScreenX(lastResult.final_x), toScreenY(lastResult.final_y));

        dc.SetPen(wxPen(*wxGREEN, 2));
        dc.SetBrush(*wxGREEN_BRUSH);
        dc.DrawCircle(toScreenX(lastResult.start_x), toScreenY(lastResult.start_y), 3); // Start

        dc.SetPen(wxPen(*wxCYAN, 2));
        dc.SetBrush(*wxCYAN_BRUSH);
        dc.DrawCircle(toScreenX(lastResult.final_x), toScreenY(lastResult.final_y), 3); // End
    }
}