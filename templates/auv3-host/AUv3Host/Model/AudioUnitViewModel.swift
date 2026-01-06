//
//  AudioUnitViewModel.swift
//  AUv3Host
//
//  MPlug AUv3 Host Template
//

import Foundation

struct AudioUnitViewModel {
    var showAudioControls = false
    var showMIDIContols = false
    var title = ""
    var message = "No Audio Unit loaded"
    var viewController: ViewController?
}
