#pragma once

#import <CoreAudioKit/AUViewController.h>
#import "MPlugAUAudioUnit.h"

// Base class is intentionally minimal - all logic is in the MPLUG_AUV3 macro-generated subclass
// The subclass implements AUAudioUnitFactory and handles all audioUnit access
@interface MPlugAUViewControllerBase : AUViewController

@end
