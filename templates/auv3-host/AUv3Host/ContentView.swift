//
//  ContentView.swift
//  AUv3Host
//
//  MPlug AUv3 Host Template
//

import AudioToolbox
import SwiftUI

struct ContentView: View {
    let hostModel: AudioUnitHostModel

    var body: some View {
        VStack(spacing: 20) {
            // Header
            VStack {
                if hostModel.audioUnitCrashed {
                    HStack(spacing: 4) {
                        Text("(\(hostModel.viewModel.title))")
                            .textSelection(.enabled)
                        Text("crashed!")
                            .foregroundColor(.red)
                    }
                } else {
                    Text(hostModel.viewModel.title)
                        .textSelection(.enabled)
                        .font(.headline)
                }
            }

            // Audio Unit View
            if !hostModel.audioUnitCrashed {
                if let viewController = hostModel.viewModel.viewController {
                    AUViewControllerUI(viewController: viewController)
                        .frame(minWidth: 400, minHeight: 200)
                } else {
                    Text(hostModel.viewModel.message)
                        .frame(minWidth: 400, minHeight: 200)
                        .background(Color.secondary.opacity(0.1))
                        .cornerRadius(8)
                }
            }

            // Audio Controls
            if hostModel.viewModel.showAudioControls {
                VStack(spacing: 8) {
                    Text("Audio Playback")
                        .font(.subheadline)
                    Button {
                        hostModel.isPlaying ? hostModel.stopPlaying() : hostModel.startPlaying()
                    } label: {
                        Text(hostModel.isPlaying ? "Stop" : "Play")
                            .frame(minWidth: 80)
                    }
                    .buttonStyle(.borderedProminent)
                }
            }

            // MIDI Status
            if hostModel.viewModel.showMIDIContols {
                Text("MIDI Input: Enabled")
                    .font(.caption)
                    .foregroundColor(.secondary)
            }

            Spacer()
        }
        .padding()
    }
}

#Preview {
    ContentView(hostModel: AudioUnitHostModel())
}
