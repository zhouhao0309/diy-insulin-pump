//
//  HealthKitCGMManager.swift
//  Loop
//
//  Reads blood glucose samples from Apple Health (written by the Ottai M8 app)
//  and feeds them to Loop as a CGMManager data source.
//
//  Project: DIY insulin pump (自研胰岛素泵)
//

import HealthKit
import LoopKit

public enum HealthKitCGMError: Error {
    case healthDataUnavailable
    case authorizationFailed
    case deallocated
}

public final class HealthKitCGMManager: CGMManager, GlucoseDisplayable {

    public static let pluginIdentifier = "HealthKitCGM"

    public static let localizedTitle = "HealthKit CGM"

    public var localizedTitle: String {
        Self.localizedTitle
    }

    public static let healthKitStorageDelay: TimeInterval = 0

    public let providesBLEHeartbeat = false

    public let managedDataInterval: TimeInterval? = nil

    public var shouldSyncToRemoteService: Bool { true }

    public let isOnboarded = true

    public let appURL: URL? = nil

    private let healthStore = HKHealthStore()

    private let bloodGlucoseType = HKObjectType.quantityType(forIdentifier: .bloodGlucose)!

    // MARK: - GlucoseDisplayable

    public var isStateValid: Bool { statusHasValidSession }

    public var trendType: GlucoseTrend? { nil }

    public var trendRate: HKQuantity? { nil }

    public var isLocal: Bool { true }

    public var glucoseRangeCategory: GlucoseRangeCategory? { nil }

    public var glucoseDisplay: GlucoseDisplayable? { self }

    // MARK: - State (persisted via rawState)

    private let delegate = WeakSynchronizedDelegate<CGMManagerDelegate>()

    private var statusObservers = WeakSynchronizedSet<CGMManagerStatusObserver>()

    public weak var cgmManagerDelegate: CGMManagerDelegate? {
        get { delegate.delegate }
        set { delegate.delegate = newValue }
    }

    public var delegateQueue: DispatchQueue! {
        get { delegate.queue }
        set { delegate.queue = newValue }
    }

    private var lastSyncDate: Date?
    private var lastSampleDate: Date?
    private var lastCommunicationDate: Date?

    private var statusHasValidSession: Bool {
        guard let lastSampleDate else { return false }
        return Date().timeIntervalSince(lastSampleDate) < .minutes(10)
    }

    public var cgmManagerStatus: CGMManagerStatus {
        CGMManagerStatus(
            hasValidSensorSession: statusHasValidSession,
            lastCommunicationDate: lastCommunicationDate ?? lastSampleDate,
            device: Self.device
        )
    }

    private static let device = HKDevice(
        name: "Ottai M8",
        manufacturer: "Ottai",
        model: "M8",
        hardwareVersion: nil,
        firmwareVersion: nil,
        softwareVersion: nil,
        localIdentifier: nil,
        udiDeviceIdentifier: nil
    )

    public init() { }

    public init?(rawState: RawStateValue) {
        if let lastSync = rawState["lastSyncDate"] as? TimeInterval {
            lastSyncDate = Date(timeIntervalSince1970: lastSync)
        }
        if let lastSample = rawState["lastSampleDate"] as? TimeInterval {
            lastSampleDate = Date(timeIntervalSince1970: lastSample)
        }
    }

    public var rawState: RawStateValue {
        var raw: RawStateValue = [:]
        if let lastSyncDate { raw["lastSyncDate"] = lastSyncDate.timeIntervalSince1970 }
        if let lastSampleDate { raw["lastSampleDate"] = lastSampleDate.timeIntervalSince1970 }
        return raw
    }

    // MARK: - Fetch

    /// Requests HealthKit read authorization for blood glucose. Shared by the fetch path
    /// and the setup/settings UI. Safe to call repeatedly; the system caches the result.
    func requestHealthKitAuthorization(completion: @escaping (Bool, Error?) -> Void) {
        healthStore.requestAuthorization(toShare: [], read: [bloodGlucoseType], completion: completion)
    }

    public func fetchNewDataIfNeeded(_ completion: @escaping (CGMReadingResult) -> Void) {
        let now = Date()

        guard HKHealthStore.isHealthDataAvailable() else {
            completion(.error(HealthKitCGMError.healthDataUnavailable))
            return
        }

        requestHealthKitAuthorization { [weak self] success, error in
            guard let self else {
                completion(.error(HealthKitCGMError.deallocated))
                return
            }
            guard success else {
                completion(.error(error ?? HealthKitCGMError.authorizationFailed))
                return
            }
            self.queryNewSamples(completion: completion, now: now)
        }
    }

    private func queryNewSamples(completion: @escaping (CGMReadingResult) -> Void, now: Date) {
        // First run: backfill the last 24 hours; afterwards only newer than last sync.
        let start = lastSyncDate ?? now.addingTimeInterval(-.hours(24))
        let predicate = HKQuery.predicateForSamples(withStart: start, end: now, options: .strictStartDate)
        let sort = NSSortDescriptor(key: HKSampleSortIdentifierStartDate, ascending: true)

        let query = HKSampleQuery(sampleType: bloodGlucoseType, predicate: predicate, limit: HKObjectQueryNoLimit, sortDescriptors: [sort]) { [weak self] _, samples, error in
            guard let self else {
                completion(.error(HealthKitCGMError.deallocated))
                return
            }
            if let error {
                completion(.error(error))
                return
            }

            let quantitySamples = (samples as? [HKQuantitySample]) ?? []

            // Filter: plausible glucose range, exclude manual fingerstick entries.
            let validSamples = quantitySamples.filter { sample in
                let mgdl = sample.quantity.doubleValue(for: .milligramsPerDeciliter)
                guard (20...800).contains(mgdl) else { return false }
                guard !sample.wasUserEntered else { return false }
                return true
            }

            // Dedupe by start date: Loop writes samples back to HealthKit with the same date,
            // so advancing lastSyncDate past each consumed date prevents feedback loops.
            var seenDates = Set<Date>()
            var newSamples: [NewGlucoseSample] = []
            var newestDate = start

            for sample in validSamples {
                let date = sample.startDate
                guard !seenDates.contains(date) else { continue }
                seenDates.insert(date)
                if date > newestDate { newestDate = date }
                newSamples.append(NewGlucoseSample(
                    date: date,
                    quantity: sample.quantity,
                    condition: nil,
                    trend: nil,
                    trendRate: nil,
                    isDisplayOnly: false,
                    wasUserEntered: false,
                    syncIdentifier: "healthkit-\(date.timeIntervalSince1970)",
                    device: Self.device
                ))
            }

            self.lastSyncDate = newestDate
            if let newestSampleDate = validSamples.map(\.startDate).max() {
                self.lastSampleDate = newestSampleDate
            }
            self.lastCommunicationDate = now

            self.notifyStatusObservers()

            completion(newSamples.isEmpty ? .noData : .newData(newSamples))
        }
        healthStore.execute(query)
    }

    // MARK: - Status observers

    public func addStatusObserver(_ observer: CGMManagerStatusObserver, queue: DispatchQueue) {
        statusObservers.insert(observer, queue: queue)
    }

    public func removeStatusObserver(_ observer: CGMManagerStatusObserver) {
        statusObservers.removeElement(observer)
    }

    private func notifyStatusObservers() {
        delegate.notify { delegate in
            delegate?.cgmManagerDidUpdateState(self)
            delegate?.cgmManager(self, didUpdate: self.cgmManagerStatus)
        }
        statusObservers.forEach { observer in
            observer.cgmManager(self, didUpdate: self.cgmManagerStatus)
        }
    }

    // MARK: - Alerts (no custom alerts in v1)

    public func acknowledgeAlert(alertIdentifier: Alert.AlertIdentifier, completion: @escaping (Error?) -> Void) {
        completion(nil)
    }

    public func getSoundBaseURL() -> URL? { nil }

    public func getSounds() -> [Alert.Sound] { [] }

    // MARK: - CustomDebugStringConvertible

    public var debugDescription: String {
        "HealthKitCGMManager(lastSyncDate: \(String(describing: lastSyncDate)), lastSampleDate: \(String(describing: lastSampleDate)))"
    }
}
