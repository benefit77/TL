function Controller() {
}

Controller.prototype.IntroductionPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.TargetDirectoryPageCallback = function() {
    var widget = gui.currentPageWidget();
    if (widget && widget.TargetDirectoryLineEdit) {
        widget.TargetDirectoryLineEdit.setText("@QT_ROOT@");
    }
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.ComponentSelectionPageCallback = function() {
    var widget = gui.currentPageWidget();
    if (widget) {
        widget.deselectAll();
        widget.selectComponent("qt.563.win32_mingw49");
        widget.selectComponent("qt.tools.win32_mingw492");
    }
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.LicenseAgreementPageCallback = function() {
    var widget = gui.currentPageWidget();
    if (widget && widget.AcceptLicenseRadioButton) {
        widget.AcceptLicenseRadioButton.setChecked(true);
    }
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.StartMenuDirectoryPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.ReadyForInstallationPageCallback = function() {
    gui.clickButton(buttons.NextButton);
}

Controller.prototype.FinishedPageCallback = function() {
    var widget = gui.currentPageWidget();
    if (widget && widget.RunItCheckBox) {
        widget.RunItCheckBox.setChecked(false);
    }
    gui.clickButton(buttons.FinishButton);
}
