//
//  CGMManager.swift
//  Loop
//
//  Copyright © 2017 LoopKit Authors. All rights reserved.
//

import LoopKit
import LoopKitUI
import MockKit

let staticCGMManagersByIdentifier: [String: CGMManager.Type] = [
    MockCGMManager.pluginIdentifier: MockCGMManager.self,
    HealthKitCGMManager.pluginIdentifier: HealthKitCGMManager.self
]

var availableStaticCGMManagers: [CGMManagerDescriptor] {
    var descriptors: [CGMManagerDescriptor] = [
        CGMManagerDescriptor(identifier: HealthKitCGMManager.pluginIdentifier, localizedTitle: HealthKitCGMManager.localizedTitle)
    ]
    if FeatureFlags.allowSimulators {
        descriptors.append(CGMManagerDescriptor(identifier: MockCGMManager.pluginIdentifier, localizedTitle: MockCGMManager.localizedTitle))
    }
    return descriptors
}

func CGMManagerFromRawValue(_ rawValue: [String: Any]) -> CGMManager? {
    guard let managerIdentifier = rawValue["managerIdentifier"] as? String,
        let rawState = rawValue["state"] as? CGMManager.RawStateValue,
        let Manager = staticCGMManagersByIdentifier[managerIdentifier]
    else {
        return nil
    }
    
    return Manager.init(rawState: rawState)
}

extension CGMManager {

    typealias RawValue = [String: Any]
    
    var rawValue: [String: Any] {
        return [
            "managerIdentifier": pluginIdentifier,
            "state": self.rawState
        ]
    }
}
