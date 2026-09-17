#include "GridScannerDialog.hpp"
#include <wx/valnum.h>
#include <wx/msgdlg.h>
#include <wx/dcclient.h>
#include <wx/dcmemory.h>
#include <wx/filedlg.h>
#include <wx/image.h>
#include <algorithm>
#include <cmath>

BEGIN_EVENT_TABLE(GridScannerDialog, wxDialog)
END_EVENT_TABLE()

static wxString g_lastStartX = "0.0";
static wxString g_lastEndX = "0.0";
static wxString g_lastStartY = "0.0";
static wxString g_lastEndY = "0.0";
static wxString g_lastStep = "0.005";
static bool g_lastStopOnFirst = true;

GridScannerDialog::GridScannerDialog(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size) {
    wxDialog::Create(parent, wxID_ANY, "Use-check Grid Scanner", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE);
    
    SetClientSize(wxSize(800, 400));
    SetMinSize(wxSize(800, 400));

    // Ensure image handlers are loaded for saving PNGs
    wxInitAllImageHandlers();

    panel = new wxPanel(this, wxID_ANY, wxDefaultPosition, wxSize(800, 400), wxTAB_TRAVERSAL);

    startXText = new wxStaticText(panel, wxID_ANY, "Start X", wxPoint(16, 16));
    startXInput = new wxTextCtrl(panel, wxID_ANY, g_lastStartX, wxPoint(70, 14), wxSize(80, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    endXText = new wxStaticText(panel, wxID_ANY, "End X", wxPoint(180, 16));
    endXInput = new wxTextCtrl(panel, wxID_ANY, g_lastEndX, wxPoint(230, 14), wxSize(80, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    startYText = new wxStaticText(panel, wxID_ANY, "Start Y", wxPoint(16, 46));
    startYInput = new wxTextCtrl(panel, wxID_ANY, g_lastStartY, wxPoint(70, 44), wxSize(80, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    endYText = new wxStaticText(panel, wxID_ANY, "End Y", wxPoint(180, 46));
    endYInput = new wxTextCtrl(panel, wxID_ANY, g_lastEndY, wxPoint(230, 44), wxSize(80, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    stepText = new wxStaticText(panel, wxID_ANY, "Step", wxPoint(16, 76));
    stepInput = new wxTextCtrl(panel, wxID_ANY, g_lastStep, wxPoint(70, 74), wxSize(80, 21), wxTE_RIGHT, wxFloatingPointValidator<double>());

    stopOnFirstToggle = new wxCheckBox(panel, wxID_ANY, "Stop on first success", wxPoint(16, 106));
    stopOnFirstToggle->SetValue(g_lastStopOnFirst);

    scanButton = new wxButton(panel, wxID_ANY, "Scan", wxPoint(180, 72), wxSize(60, 25));
    scanButton->Bind(wxEVT_BUTTON, &GridScannerDialog::OnScanClick, this);

    abortButton = new wxButton(panel, wxID_ANY, "Abort", wxPoint(245, 72), wxSize(60, 25));
    abortButton->Disable();
    abortButton->Bind(wxEVT_BUTTON, &GridScannerDialog::OnAbortClick, this);

    saveImageButton = new wxButton(panel, wxID_ANY, "Save Image", wxPoint(310, 72), wxSize(80, 25));
    saveImageButton->Disable();
    saveImageButton->Bind(wxEVT_BUTTON, &GridScannerDialog::OnSaveImageClick, this);

    resultsOutput = new wxTextCtrl(panel, wxID_ANY, "", wxPoint(16, 130), wxSize(388, 210), wxTE_MULTILINE | wxTE_READONLY);

    closeButton = new wxButton(panel, wxID_ANY, "Close", wxPoint(160, 355), wxSize(90, 25));
    closeButton->Bind(wxEVT_BUTTON, &GridScannerDialog::OnCloseClick, this);

    // Setup Map Visualizer Canvas
    mapCanvas = new wxPanel(panel, wxID_ANY, wxPoint(420, 20), wxSize(360, 360));
    mapCanvas->SetBackgroundColour(*wxBLACK);
    mapCanvas->SetCursor(wxCursor(wxCURSOR_CROSS));
    
    // Bind Canvas Events
    mapCanvas->Bind(wxEVT_PAINT, &GridScannerDialog::OnPaintCanvas, this);
    mapCanvas->Bind(wxEVT_MOUSEWHEEL, &GridScannerDialog::OnMouseWheel, this);
    mapCanvas->Bind(wxEVT_LEFT_DOWN, &GridScannerDialog::OnMouseLeftDown, this);
    mapCanvas->Bind(wxEVT_LEFT_UP, &GridScannerDialog::OnMouseLeftUp, this);
    mapCanvas->Bind(wxEVT_MOTION, &GridScannerDialog::OnMouseMove, this);
}

GridScannerDialog::~GridScannerDialog() {}

void GridScannerDialog::OnAbortClick(wxCommandEvent& event) {
    abortScan = true;
    abortButton->Disable();
    resultsOutput->AppendText("\nAborting... please wait.");
}

void GridScannerDialog::OnSaveImageClick(wxCommandEvent& event) {
    if (!hasData) return;

    wxString filename = wxFileSelector("Save Adaptive High-Res Map Image", "", "", ".png", "PNG files (*.png)|*.png", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (!filename.empty()) {
        
        // 1. Frame tightly around the grid, allowing the aspect ratio to naturally stretch.
        double margin = 4.0; 
        double viewMinX = scanMinX - margin;
        double viewMaxX = scanMaxX + margin;
        double viewMinY = scanMinY - margin;
        double viewMaxY = scanMaxY + margin;

        double viewWidth = viewMaxX - viewMinX;
        double viewHeight = viewMaxY - viewMinY;
        if (viewWidth < 0.1) viewWidth = 0.1; // Prevent mathematical errors on 1D lines
        if (viewHeight < 0.1) viewHeight = 0.1;
        
        // 2. Adaptive Resolution Scaling
        // Target an absolutely massive 36,000 pixels on the longest side.
        int maxResolution = 36000;
        double scale = maxResolution / std::max(viewWidth, viewHeight);
        
        // Cap scale extremely high (10,000 pixels per map unit) to allow insane zooming 
        // without blowing up on microscopic 0.001 x 0.001 grids.
        if (scale > 10000.0) scale = 10000.0; 

        int imgW = std::max(1, (int)(viewWidth * scale));
        int imgH = std::max(1, (int)(viewHeight * scale));

        wxBitmap bitmap;
        // Fallback loop in case the OS rejects the massive RAM allocation
        while (scale > 100.0) {
            imgW = std::max(1, (int)(viewWidth * scale));
            imgH = std::max(1, (int)(viewHeight * scale));
            bitmap.Create(imgW, imgH);
            if (bitmap.IsOk()) break;
            scale /= 1.5; 
        }

        if (!bitmap.IsOk()) {
            wxMessageBox("Failed to allocate memory. Your system lacks sufficient RAM.", "Error", wxOK | wxICON_ERROR);
            return;
        }

        wxMemoryDC memDC(bitmap);
        memDC.SetBackground(*wxBLACK_BRUSH);
        memDC.Clear();

        auto toImgX = [&](double wx) { return (wx - viewMinX) * scale; };
        auto toImgY = [&](double wy) { return imgH - ((wy - viewMinY) * scale); };

        // 3. Draw Local Map Linedefs
        // FIXED THICKNESS: 4 pixels. Prevents lines from bloating out of control at extreme scales.
        memDC.SetPen(wxPen(wxColour(120, 120, 120), 4));
        for (const auto& line : lastMapLines) {
            if (std::max(line.x1, line.x2) < viewMinX || std::min(line.x1, line.x2) > viewMaxX ||
                std::max(line.y1, line.y2) < viewMinY || std::min(line.y1, line.y2) > viewMaxY) {
                continue; 
            }
            memDC.DrawLine(toImgX(line.x1), toImgY(line.y1), toImgX(line.x2), toImgY(line.y2));
        }

        // 4. Draw the Scan Bounding Box
        // FIXED THICKNESS: 4 pixels. Prevents wxPENSTYLE_DOT from drawing giant circles.
        memDC.SetPen(wxPen(wxColour(0, 100, 255), 4, wxPENSTYLE_DOT)); 
        memDC.SetBrush(*wxTRANSPARENT_BRUSH);
        double rectX = toImgX(scanMinX);
        double rectY = toImgY(scanMaxY); // Top-left for drawing
        double rectW = (scanMaxX - scanMinX) * scale;
        double rectH = (scanMaxY - scanMinY) * scale;
        memDC.DrawRectangle(rectX, rectY, rectW, rectH);

        // 5. Draw the Successful Grid Coordinates
        memDC.SetPen(wxPen(*wxGREEN, 1));
        memDC.SetBrush(*wxGREEN_BRUSH);
        
        double step = 0.005;
        g_lastStep.ToDouble(&step);
        
        // Points still scale dynamically so they maintain their relative gaps
        double ptRadius = (step * scale) * 0.40; 
        if (ptRadius < 1.0) ptRadius = 1.0; 
        
        for (const auto& pt : lastScanResults) {
            memDC.DrawCircle(toImgX(pt.first), toImgY(pt.second), ptRadius); 
        }
        
        memDC.SelectObject(wxNullBitmap); 
        
        // 6. Output to PNG
        if (bitmap.ConvertToImage().SaveFile(filename, wxBITMAP_TYPE_PNG)) {
            wxMessageBox(wxString::Format("Adaptive image saved successfully at %dx%d resolution.", imgW, imgH), "Success", wxOK | wxCENTRE);
        } else {
            wxMessageBox("Failed to save the image file.", "Error", wxOK | wxICON_ERROR);
        }
    }
}

void GridScannerDialog::OnScanClick(wxCommandEvent& event) {
    double startX, endX, startY, endY, step;
    if (!startXInput->GetValue().ToDouble(&startX) || !endXInput->GetValue().ToDouble(&endX) ||
        !startYInput->GetValue().ToDouble(&startY) || !endYInput->GetValue().ToDouble(&endY) ||
        !stepInput->GetValue().ToDouble(&step) || step <= 0.0) {
        wxMessageBox("Invalid grid parameters.", "Error", wxOK | wxICON_ERROR);
        return;
    }

    g_lastStartX = startXInput->GetValue();
    g_lastEndX = endXInput->GetValue();
    g_lastStartY = startYInput->GetValue();
    g_lastEndY = endYInput->GetValue();
    g_lastStep = stepInput->GetValue();
    g_lastStopOnFirst = stopOnFirstToggle->GetValue();

    scanMinX = std::min(startX, endX);
    scanMaxX = std::max(startX, endX);
    scanMinY = std::min(startY, endY);
    scanMaxY = std::max(startY, endY);

    // Reset Viewport
    zoom = 1.0;
    panX = 0.0;
    panY = 0.0;

    abortScan = false;
    scanButton->Disable();
    saveImageButton->Disable();
    abortButton->Enable();
    resultsOutput->SetValue("Scanning... please wait.");
    
    hasData = false;
    mapCanvas->Refresh();

    auto progressCb = [&](size_t checks) {
        resultsOutput->SetValue(wxString::Format("Scanning... %zu coordinates tested.", checks));
        wxYield(); 
    };

    auto resultsData = xdre::runUseGridScanner(startX, endX, startY, endY, step, g_lastStopOnFirst, abortScan, progressCb);
    
    size_t totalChecks = resultsData.first;
    lastScanResults = resultsData.second;

    resultsOutput->Clear();
    if (abortScan) {
        resultsOutput->AppendText(wxString::Format("Scan aborted. Tested %zu coordinates.\n\n", totalChecks));
    } else {
        resultsOutput->AppendText(wxString::Format("Scan complete. Tested %zu coordinates.\n\n", totalChecks));
    }

    if (lastScanResults.empty()) {
        resultsOutput->AppendText("No successful coordinates found.");
    } else {
        resultsOutput->AppendText(wxString::Format("Found %zu successful coordinates:\n", lastScanResults.size()));
        
        double currentX = lastScanResults[0].first;
        double startY = lastScanResults[0].second;
        double lastY = startY;
        
        // Use 10% of the step as a safe epsilon margin to prevent floating-point rounding errors from breaking the chain
        double epsilon = step * 0.1; 
        
        for (size_t i = 1; i < lastScanResults.size(); ++i) {
            double x = lastScanResults[i].first;
            double y = lastScanResults[i].second;
            
            // If we are on the same X line, and the Y distance is exactly one step away, it is contiguous
            if (std::abs(x - currentX) < epsilon && std::abs(y - lastY - step) < epsilon) {
                lastY = y;
            } else {
                // The contiguous chain broke. Print the previous chain.
                if (std::abs(startY - lastY) < epsilon) {
                    // Single isolated coordinate
                    resultsOutput->AppendText(wxString::Format("[%.4f, %.4f]\n", currentX, startY));
                } else {
                    // Ranged coordinates
                    resultsOutput->AppendText(wxString::Format("[%.4f, %.4f:%.4f]\n", currentX, startY, lastY));
                }
                
                // Start a new chain
                currentX = x;
                startY = y;
                lastY = y;
            }
        }
        
        // Always flush the final chain at the end of the loop
        if (std::abs(startY - lastY) < epsilon) {
            resultsOutput->AppendText(wxString::Format("[%.4f, %.4f]\n", currentX, startY));
        } else {
            resultsOutput->AppendText(wxString::Format("[%.4f, %.4f:%.4f]\n", currentX, startY, lastY));
        }
    }

    lastMapLines = xdre::getMapLines();
    hasData = true;
    mapCanvas->Refresh();

    scanButton->Enable();
    abortButton->Disable();
    saveImageButton->Enable();
}

void GridScannerDialog::OnCloseClick(wxCommandEvent& event) {
    abortScan = true; 
    Close();
}

// --- Canvas Interactions ---

void GridScannerDialog::OnMouseWheel(wxMouseEvent& event) {
    if (!hasData) return;
    if (event.GetWheelRotation() > 0) {
        zoom *= 1.25;
    } else {
        zoom /= 1.25;
    }
    mapCanvas->Refresh();
}

void GridScannerDialog::OnMouseLeftDown(wxMouseEvent& event) {
    if (!hasData) return;
    isDragging = true;
    lastMouseX = event.GetX();
    lastMouseY = event.GetY();
    mapCanvas->CaptureMouse();
}

void GridScannerDialog::OnMouseLeftUp(wxMouseEvent& event) {
    if (isDragging) {
        isDragging = false;
        if (mapCanvas->HasCapture()) {
            mapCanvas->ReleaseMouse();
        }
    }
}

void GridScannerDialog::OnMouseMove(wxMouseEvent& event) {
    if (isDragging && event.Dragging() && event.LeftIsDown()) {
        panX += (event.GetX() - lastMouseX);
        panY += (event.GetY() - lastMouseY);
        lastMouseX = event.GetX();
        lastMouseY = event.GetY();
        mapCanvas->Refresh();
    }
}

// --- Drawing Logic ---

void GridScannerDialog::OnPaintCanvas(wxPaintEvent& event) {
    wxPaintDC dc(mapCanvas);
    int cw, ch;
    mapCanvas->GetClientSize(&cw, &ch);
    DrawMap(dc, cw, ch);
}

void GridScannerDialog::DrawMap(wxDC& dc, int cw, int ch) {
    dc.SetBackground(*wxBLACK_BRUSH);
    dc.Clear();
    if (!hasData) return;

    double margin = 256.0;
    double viewMinX = scanMinX - margin;
    double viewMaxX = scanMaxX + margin;
    double viewMinY = scanMinY - margin;
    double viewMaxY = scanMaxY + margin;

    double viewWidth = viewMaxX - viewMinX;
    double viewHeight = viewMaxY - viewMinY;
    double size = std::max(viewWidth, viewHeight);
    if (size < 1.0) size = 1.0; 

    // Find center of scan grid to act as the anchor point
    double cx = (viewMinX + viewMaxX) / 2.0;
    double cy = (viewMinY + viewMaxY) / 2.0;

    double baseScaleX = cw / size;
    double baseScaleY = ch / size;

    // Apply zoom and panning offsets relative to the center of the canvas
    auto toScreenX = [&](double wx) { return (cw / 2.0) + ((wx - cx) * baseScaleX * zoom) + panX; };
    auto toScreenY = [&](double wy) { return (ch / 2.0) - ((wy - cy) * baseScaleY * zoom) + panY; }; // Y inverted for screen

    // 1. Draw Map Linedefs (Grey)
    dc.SetPen(wxPen(wxColour(120, 120, 120), 1));
    for (const auto& line : lastMapLines) {
        dc.DrawLine(toScreenX(line.x1), toScreenY(line.y1), toScreenX(line.x2), toScreenY(line.y2));
    }

    // 2. Draw Scan Bounding Box (Blue)
    dc.SetPen(wxPen(wxColour(0, 100, 255), 1, wxPENSTYLE_DOT));
    dc.SetBrush(*wxTRANSPARENT_BRUSH);
    
    double rectX = toScreenX(scanMinX);
    double rectY = toScreenY(scanMaxY);
    double rectW = (scanMaxX - scanMinX) * baseScaleX * zoom;
    double rectH = (scanMaxY - scanMinY) * baseScaleY * zoom;
    dc.DrawRectangle(rectX, rectY, rectW, rectH);

    // 3. Draw Successful Grid Coordinates (Bright Green)
    dc.SetPen(wxPen(*wxGREEN, 1));
    dc.SetBrush(*wxGREEN_BRUSH);
    for (const auto& pt : lastScanResults) {
        // Keeps the circles exactly 2px in screen space so they never become giant blobs when zoomed
        dc.DrawCircle(toScreenX(pt.first), toScreenY(pt.second), 2); 
    }
}