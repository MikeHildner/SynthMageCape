import UIKit
import SwiftUI
import Shared

// The screen itself is not written in Swift. It is the same Kotlin screen the
// Android app shows (CapeScreen, in the shared module), which arrives here as
// a framework called Shared. MainViewController() is the Kotlin function in
// shared/src/iosMain that wraps that screen in something iOS can display.
struct ComposeView: UIViewControllerRepresentable {
    func makeUIViewController(context: Context) -> UIViewController {
        MainViewControllerKt.MainViewController()
    }

    func updateUIViewController(_ uiViewController: UIViewController, context: Context) {}
}

struct ContentView: View {
    var body: some View {
        // The Kotlin screen keeps clear of the status bar and the home
        // indicator by itself, so let it have the whole display.
        ComposeView()
            .ignoresSafeArea()
    }
}
