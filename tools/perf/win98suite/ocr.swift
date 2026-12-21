// ocr: text in screenshots, with macOS Vision (no other dependency).
//
//   swiftc -O -o ocr ocr.swift     (w98.py builds it on first use)
//   ./ocr shot.png [more.png ...]
//
// Prints one JSON object per line and image:
//   {"image": "...", "width": 800, "height": 600,
//    "lines": [{"text": "...", "confidence": 0.98, "x": 116, "y": 470, "w": 410, "h": 14}, ...]}
// Boxes are in image pixels from the top left; lines are sorted top to bottom.
import AppKit
import Foundation
import Vision

func recognize(_ path: String) -> [String: Any] {
    guard let image = NSImage(contentsOfFile: path),
          let cg = image.cgImage(forProposedRect: nil, context: nil, hints: nil) else {
        return ["image": path, "error": "cannot read image"]
    }
    let w = Double(cg.width), h = Double(cg.height)
    var lines: [[String: Any]] = []
    let request = VNRecognizeTextRequest { req, _ in
        for case let obs as VNRecognizedTextObservation in req.results ?? [] {
            guard let top = obs.topCandidates(1).first else { continue }
            let b = obs.boundingBox  // normalized, origin bottom left
            lines.append([
                "text": top.string,
                "confidence": Double(top.confidence),
                "x": Int((b.minX * w).rounded()), "y": Int(((1 - b.maxY) * h).rounded()),
                "w": Int((b.width * w).rounded()), "h": Int((b.height * h).rounded()),
            ])
        }
    }
    request.recognitionLevel = .accurate
    request.usesLanguageCorrection = false
    // Small 1990s bitmap fonts: let Vision look at text down to ~1% of the height.
    request.minimumTextHeight = 0.01
    do {
        try VNImageRequestHandler(cgImage: cg, options: [:]).perform([request])
    } catch {
        return ["image": path, "error": "\(error)"]
    }
    lines.sort { (($0["y"] as! Int), ($0["x"] as! Int)) < (($1["y"] as! Int), ($1["x"] as! Int)) }
    return ["image": path, "width": cg.width, "height": cg.height, "lines": lines]
}

for path in CommandLine.arguments.dropFirst() {
    let data = try! JSONSerialization.data(withJSONObject: recognize(path), options: [.sortedKeys])
    print(String(data: data, encoding: .utf8)!)
}
