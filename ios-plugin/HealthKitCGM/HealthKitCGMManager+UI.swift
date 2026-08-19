//
//  HealthKitCGMManager+UI.swift
//  Loop
//
//  Minimal UI for the HealthKit CGM manager: authorization onboarding + settings.
//

import UIKit
import SwiftUI
import HealthKit
import LoopKit
import LoopKitUI

extension HealthKitCGMManager: CGMManagerUI {

    // MARK: - DeviceManagerUI

    public static var onboardingImage: UIImage? {
        UIImage(systemName: "heart.text.square")
    }

    public var smallImage: UIImage? {
        UIImage(systemName: "heart.text.square")
    }

    // MARK: - CGMManagerUI

    public static func setupViewController(
        bluetoothProvider: BluetoothProvider,
        displayGlucosePreference: DisplayGlucosePreference,
        colorPalette: LoopUIColorPalette,
        allowDebugFeatures: Bool,
        prefersToSkipUserInteraction: Bool
    ) -> SetupUIResult<CGMManagerViewController, CGMManagerUI> {
        let manager = HealthKitCGMManager()
        let controller = HealthKitCGMSetupViewController(manager: manager)
        return .userInteractionRequired(controller)
    }

    public func settingsViewController(
        bluetoothProvider: BluetoothProvider,
        displayGlucosePreference: DisplayGlucosePreference,
        colorPalette: LoopUIColorPalette,
        allowDebugFeatures: Bool
    ) -> CGMManagerViewController {
        let view = HealthKitCGMSettingsView(manager: self)
        let hostingController = DismissibleHostingController(content: view, isModalInPresentation: false, colorPalette: colorPalette)
        hostingController.navigationItem.backButtonDisplayMode = .generic
        let nav = CGMManagerSettingsNavigationViewController(rootViewController: hostingController)
        nav.navigationBar.prefersLargeTitles = true
        return nav
    }

    // MARK: - CGMStatusIndicator (no custom status in v1)

    public var cgmStatusBadge: DeviceStatusBadge? { nil }

    public var cgmStatusHighlight: DeviceStatusHighlight? { nil }

    public var cgmLifecycleProgress: DeviceLifecycleProgress? { nil }
}

// MARK: - Setup view controller

final class HealthKitCGMSetupViewController: UIHostingController<HealthKitCGMAuthView>, CGMManagerOnboarding, CompletionNotifying {

    public weak var cgmManagerOnboardingDelegate: CGMManagerOnboardingDelegate?

    public weak var completionDelegate: CompletionDelegate?

    private let manager: HealthKitCGMManager

    init(manager: HealthKitCGMManager) {
        self.manager = manager
        var view = HealthKitCGMAuthView(manager: manager, onAuthorized: nil)
        super.init(rootView: view)
        view.onAuthorized = { [weak self] in
            self?.completeOnboarding()
        }
        self.rootView = view
    }

    required init?(coder aDecoder: NSCoder) {
        fatalError("init(coder:) has not been implemented")
    }

    /// Called by the auth view after HealthKit authorization succeeds.
    func completeOnboarding() {
        cgmManagerOnboardingDelegate?.cgmManagerOnboarding(didOnboardCGMManager: manager)
        completionDelegate?.completionNotifyingDidComplete(self)
    }
}

// MARK: - Auth view (onboarding)

struct HealthKitCGMAuthView: View {

    private let manager: HealthKitCGMManager

    /// Called when the user taps "authorize" and HealthKit authorization succeeds.
    var onAuthorized: (() -> Void)?

    @State private var isAuthorizing = false
    @State private var errorMessage: String?

    init(manager: HealthKitCGMManager, onAuthorized: (() -> Void)?) {
        self.manager = manager
        self.onAuthorized = onAuthorized
    }

    var body: some View {
        VStack(spacing: 24) {
            Image(systemName: "heart.text.square")
                .font(.system(size: 64))
                .foregroundColor(.accentColor)
            Text("HealthKit CGM")
                .font(.title2.bold())
            Text("从苹果健康读取血糖数据（欧态健康 App 写入）。Loop 将使用健康库中的血糖进行闭环计算。")
                .font(.subheadline)
                .foregroundColor(.secondary)
                .multilineTextAlignment(.center)
            if let errorMessage {
                Text(errorMessage)
                    .font(.footnote)
                    .foregroundColor(.red)
            }
            Button {
                authorize()
            } label: {
                Text(isAuthorizing ? "正在授权…" : "授权健康数据")
                    .frame(maxWidth: .infinity)
            }
            .buttonStyle(.borderedProminent)
            .disabled(isAuthorizing)
        }
        .padding()
    }

    private func authorize() {
        isAuthorizing = true
        errorMessage = nil
        manager.requestHealthKitAuthorization { [self] success, error in
            DispatchQueue.main.async {
                isAuthorizing = false
                if success {
                    onAuthorized?()
                } else {
                    errorMessage = error?.localizedDescription ?? "授权失败，请在系统设置中检查健康数据权限"
                }
            }
        }
    }
}

// MARK: - Settings view

struct HealthKitCGMSettingsView: View {

    private let manager: HealthKitCGMManager

    @State private var lastUpdated: String = "—"
    @State private var sessionValid: Bool = false

    init(manager: HealthKitCGMManager) {
        self.manager = manager
    }

    var body: some View {
        Form {
            Section(header: Text("数据源")) {
                row(title: "来源", value: "苹果健康（欧态 M8）")
                row(title: "最后数据", value: lastUpdated)
                row(title: "传感器状态", value: sessionValid ? "正常" : "无数据/超时")
            }
            Section(footer: Text("数据由欧态健康等 App 写入苹果健康，本插件定时读取。")) {
                Button("重新请求授权") {
                    manager.requestHealthKitAuthorization { _, _ in }
                }
            }
        }
        .navigationTitle("HealthKit CGM")
        .onAppear(perform: refresh)
    }

    private func refresh() {
        let status = manager.cgmManagerStatus
        sessionValid = status.hasValidSensorSession
        if let date = status.lastCommunicationDate {
            lastUpdated = Self.dateFormatter.string(from: date)
        }
    }

    private func row(title: String, value: String) -> some View {
        HStack {
            Text(title)
                .foregroundColor(.secondary)
            Spacer()
            Text(value)
                .multilineTextAlignment(.trailing)
        }
    }

    private static let dateFormatter: DateFormatter = {
        let formatter = DateFormatter()
        formatter.dateStyle = .short
        formatter.timeStyle = .short
        return formatter
    }()
}
