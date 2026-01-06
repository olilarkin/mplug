//
//  AudioUnitHostModel.swift
//  AUv3Host
//
//  MPlug AUv3 Host Template
//

import SwiftUI
import CoreMIDI
import AudioToolbox
import AVFAudio

@MainActor
@Observable
class AudioUnitHostModel {
    private let playEngine = SimplePlayEngine()

    var viewModel = AudioUnitViewModel()

    var isPlaying: Bool { playEngine.isPlaying }

    var audioUnitCrashed = false

    let type: String
    let subType: String
    let manufacturer: String

    let wantsAudio: Bool
    let wantsMIDI: Bool
    let isFreeRunning: Bool

    let auValString: String

    private let instanceInvalidationNotification = Notification.Name(
        String(kAudioComponentInstanceInvalidationNotification)
    )

    init(type: String = "aufx", subType: String = "gain", manufacturer: String = "MPlg") {
        self.type = type
        self.subType = subType
        self.manufacturer = manufacturer

        let wantsAudio = type.fourCharCode == kAudioUnitType_MusicEffect ||
                         type.fourCharCode == kAudioUnitType_Effect
        self.wantsAudio = wantsAudio

        let wantsMIDI = type.fourCharCode == kAudioUnitType_MIDIProcessor ||
                        type.fourCharCode == kAudioUnitType_MusicDevice ||
                        type.fourCharCode == kAudioUnitType_MusicEffect
        self.wantsMIDI = wantsMIDI

        let isFreeRunning = type.fourCharCode == kAudioUnitType_MIDIProcessor ||
                            type.fourCharCode == kAudioUnitType_MusicDevice ||
                            type.fourCharCode == kAudioUnitType_Generator
        self.isFreeRunning = isFreeRunning

        auValString = "\(type) \(subType) \(manufacturer)"

        setupNotifications()
        loadAudioUnit()
    }

    private func loadAudioUnit() {
        Task {
            let viewController = await playEngine.initComponent(
                type: type,
                subType: subType,
                manufacturer: manufacturer
            )

            self.viewModel = AudioUnitViewModel(
                showAudioControls: self.wantsAudio,
                showMIDIContols: self.wantsMIDI,
                title: self.auValString,
                message: "Successfully loaded (\(self.auValString))",
                viewController: viewController
            )

            if self.isFreeRunning {
                self.playEngine.startPlaying()
            }
        }
    }

    private func setupNotifications() {
        NotificationCenter.default.addObserver(
            forName: instanceInvalidationNotification,
            object: nil,
            queue: nil
        ) { [weak self] notification in
            guard let self = self else { return }
            if notification.object is AUAudioUnit {
                Task { @MainActor in
                    self.audioUnitCrashed = true
                }
            }
        }
    }

    deinit {
        NotificationCenter.default.removeObserver(self, name: instanceInvalidationNotification, object: nil)
    }

    func startPlaying() {
        playEngine.startPlaying()
    }

    func stopPlaying() {
        playEngine.stopPlaying()
    }
}
