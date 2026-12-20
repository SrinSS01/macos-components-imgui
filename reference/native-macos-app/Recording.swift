import AppKit
import CoreImage
import ScreenCaptureKit

/// Keep the screen timestamps. Missing samples must not be interpreted as 60Hz frames.
final class Recording: NSObject, SCStreamOutput, @unchecked Sendable {
    private let queue = DispatchQueue(label:"org.macui.capture")
    private let context = CIContext()
    private let url: URL
    private var timestamps: [Double] = []
    private var errors: [String] = []
    private var triggerTime: Double = 0

    init(folder: URL) throws {
        self.url = folder
        try FileManager.default.createDirectory(at:folder,withIntermediateDirectories:true)
    }

    func stream(_ stream: SCStream, didOutputSampleBuffer sample: CMSampleBuffer, of type: SCStreamOutputType) {
        guard sample.isValid, let buffer = sample.imageBuffer,
              let info = (CMSampleBufferGetSampleAttachmentsArray(sample,createIfNecessary:false)
                          as? [[SCStreamFrameInfo:Any]])?.first,
              info[.status] as? Int == SCFrameStatus.complete.rawValue else { return }
        let file = url.appendingPathComponent(String(format:"%04d.png",timestamps.count))
        do {
            try context.writePNGRepresentation(of:CIImage(cvPixelBuffer:buffer),to:file,
                                                format:.RGBA8,colorSpace:CGColorSpace(name:CGColorSpace.sRGB)!)
            timestamps.append(sample.presentationTimeStamp.seconds)
        } catch { errors.append(error.localizedDescription) }
    }

    @MainActor func record(filter: SCContentFilter, config: SCStreamConfiguration, toggle: NSSwitch?,
                           metadata: [String:Any]) async throws {
        config.minimumFrameInterval = CMTime(value:1,timescale:120)
        config.pixelFormat = kCVPixelFormatType_32BGRA
        config.queueDepth = 6
        let stream = SCStream(filter:filter,configuration:config,delegate:nil)
        try stream.addStreamOutput(self,type:.screen,sampleHandlerQueue:queue)
        try await stream.startCapture()
        try await Task.sleep(for:.milliseconds(250))
        triggerTime = CMClockGetTime(CMClockGetHostTimeClock()).seconds
        toggle?.animator().state = .on
        try await Task.sleep(for:.milliseconds(toggle == nil ? 2400 : 1200))
        try await stream.stopCapture()
        try queue.sync {
            guard !timestamps.isEmpty,errors.isEmpty else { throw Failure("Stream failed \(errors)") }
            var result = metadata
            result["trigger"] = toggle == nil ? "marker during ongoing spinner animation" : "NSSwitch.animator().state = .on"
            result["state"] = toggle == nil ? "spinning" : "off-to-on"
            result["triggerTime"] = triggerTime
            result["timestamps"] = timestamps
            result["timebase"] = "seconds (sample PTS, trigger from CMClockGetHostTimeClock)"
            try JSONSerialization.data(withJSONObject:result,options:[.prettyPrinted,.sortedKeys])
                .write(to:url.appendingPathComponent("frames.json"))
            print("Saved",timestamps.count,"frames")
        }
    }
}
