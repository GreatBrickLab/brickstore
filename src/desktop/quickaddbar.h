// Copyright (C) 2004-2026 Robert Griebl
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <QFrame>
#include <QImage>
#include <QJsonObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QVector>

#include "bricklink/global.h"
#include "desktop/databaseresetguard.h"
#include "desktop/view.h"

QT_FORWARD_DECLARE_CLASS(QCheckBox)
QT_FORWARD_DECLARE_CLASS(QComboBox)
QT_FORWARD_DECLARE_CLASS(QCompleter)
QT_FORWARD_DECLARE_CLASS(QLabel)
QT_FORWARD_DECLARE_CLASS(QLineEdit)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QSpinBox)
QT_FORWARD_DECLARE_CLASS(QStandardItemModel)
QT_FORWARD_DECLARE_CLASS(QTimer)
QT_FORWARD_DECLARE_CLASS(QToolButton)

#if defined(BS_HAS_PHONE_CAMERA)
class PhoneCameraDialog;
namespace Scanner {
class PhoneCameraServer;
#if defined(BS_HAS_PHONE_RELAY)
class PhoneCameraRelayClient;
#endif
}
#endif

class QuickAddBar : public QFrame
{
    Q_OBJECT
public:
    explicit QuickAddBar(QWidget *parent = nullptr);
    ~QuickAddBar() override;

    void attach(View *view);
    void focusSearch();
    void setAddItemsDockVisible(bool visible);

    const BrickLink::Item *currentItem() const { return m_currentItem; }
    const BrickLink::Color *currentColor() const;

    void selectItem(const BrickLink::Item *item);
    void selectColor(const BrickLink::Color *color);
    void setQuantity(int qty);
    void setCondition(BrickLink::Condition cond);
    void setMergeEnabled(bool merge);

    QString activeDrawer() const;
    void setActiveDrawer(const QString &drawer);
    void promptNewDrawer();
    // Editable verify prompt for a drawer code. Returns a null string when cancelled.
    QString verifyDrawerCode(const QString &proposed, const QString &title);
    void setInteractiveDrawerVerify(bool on) { m_interactiveDrawerVerify = on; }

    struct ScanCandidate {
        const BrickLink::Item *item = nullptr;
        const BrickLink::Color *color = nullptr;
        double score = 0.0;
        bool phoneExtra = false;
    };

    // scanDrawer is the drawer that was active when the item was scanned
    bool addCurrentItem(const QString &scanDrawer = QString(), const BrickLink::Color *forcedColor = nullptr,
                        int boxCount = 1, const QString &boxNote = QString());
    // Same path as a drawer barcode scanned on the phone.
    void applyScannedDrawer(const QString &code);

    // Auto-add on phone scan + in-place runner-up candidate swapping
    bool isAutoAddOnScan() const { return m_autoAddOnScan; }
    void setAutoAddOnScan(bool enabled);

    // Waits if a drawer prompt is still open. The target defaults to the current view.
    static double AutoAddMinimumScore();
    void applyScannedCandidates(const QVector<ScanCandidate> &candidates, const QImage &photo = QImage(),
                                const View::ScanTarget &target = View::ScanTarget(),
                                const QJsonObject &phoneScan = QJsonObject(),
                                bool chosenCandidate = false,
                                int boxCount = 1, const QString &boxNote = QString(),
                                bool confirmedPick = false);
    QImage lastScanPhoto() const { return m_lastScanPhoto; }
    bool swapLastAddedToCandidate(int index);
    bool cycleNextMatch();
    void clearScanCandidates();

    const QVector<ScanCandidate> &lastCandidates() const { return m_lastCandidates; }
    int activeCandidateIndex() const { return m_activeCandidateIndex; }
    // This is the existing lot, if the scan was merged: use View::changeLastPhoneScanLot() to edit it.
    BrickLink::Lot *lastAutoAddedLot() const;
    bool hasAutoAddedLot() const;

    // Compact Cockpit mode hides controls that Sorting Cockpit's own chrome provides
    void setCompactCockpitMode(bool compact);
    bool isCompactCockpitMode() const { return m_compactCockpitMode; }

    // Selects a phone-scanned item (and the predicted color when it is valid) and readies the
    // bar so that pressing Enter adds it. score is the match confidence in the range 0..1.
    void applyScannedMatch(const BrickLink::Item *item, const BrickLink::Color *color, double score);
    void showScanMessage(const QString &text, bool error = false);
#if defined(BS_HAS_PHONE_CAMERA)
    void showPhoneCamera();
    bool startPhoneCameraServer();
    void stopPhoneCamera();
    bool isPhoneCameraRunning() const;
    bool isPhoneConnected() const { return m_phoneConnected; }
    QString phoneSessionUrl() const;
    QString phoneStatusText() const { return m_phoneStatus; }
    Scanner::PhoneCameraServer *phoneCameraServer() const { return m_phoneCamera; }
    bool phoneStatusIsError() const { return m_phoneStatusError; }
    QImage phoneSessionQrImage(int size = 180) const;
    bool isPhoneRelayMode() const;
    void setPhoneRelayMode(bool relay);
    static QString defaultPhoneRelayUrl() { return QStringLiteral("https://brickstore-cam-staging.gbl.rocks"); }
    QString phoneRelayUrl() const;
    void setPhoneRelayUrl(const QString &url);
    bool isPhoneRelayActive() const;
    QString phoneRelayStatusText() const;
#if defined(BS_HAS_PHONE_RELAY)
    Scanner::PhoneCameraRelayClient *phoneRelayClient() const { return m_phoneRelay; }
#endif
#endif

    QLineEdit *drawerEdit() const { return m_drawerEdit; }
    QToolButton *newDrawerButton() const { return m_newDrawerButton; }
    QLineEdit *searchEdit() const { return m_searchEdit; }
    QToolButton *recentDropdownButton() const { return m_recentDropdownBtn; }
    void toggleRecentDropdown();
    QComboBox *colorCombo() const { return m_colorCombo; }
    QSpinBox *qtySpin() const { return m_qtySpin; }
    QComboBox *conditionCombo() const { return m_condCombo; }
    QCheckBox *mergeCheck() const { return m_mergeCheck; }
    QPushButton *addButton() const { return m_addButton; }
    QLabel *statusLabel() const { return m_statusLabel; }

    // Test hooks for Quick-Add history and the hover photo preview
    void showQuickAddHistory(bool force = false);
    QCompleter *completer() const { return m_completer; }
    QWidget *hoverPreview() const { return m_hoverPreview; }
    bool isHoverPreviewVisible() const { return m_hoverPreview && m_hoverPreview->isVisible(); }
    const BrickLink::Item *hoverPreviewItem() const { return m_hoverItem; }

    static QVector<const BrickLink::Item *> rankItems(const QString &query, int maxResults = 20);

signals:
    void toggleAddItemsRequested();
    void multiPartScanRequested();
    void autoAddOnScanChanged(bool enabled);
    void scanCandidatesChanged();
    void partScanned(const BrickLink::Item *item, const BrickLink::Color *color);
    void manualRecentAdded(const BrickLink::Item *item, const BrickLink::Color *color);
    void cameraScanRecorded(const BrickLink::Item *item, const BrickLink::Color *color,
                            const QImage &photo, double confidence, BrickLink::Lot *lot);
    void phoneCameraStateChanged(bool running, bool connected, const QString &status, bool error);
    void phoneRelayStateChanged();
    // A receiver sets handled, if it takes care of the photo itself (e.g. the Multi-Part Mat)
    void phonePhotoReceived(const QImage &image, bool *handled);
    void phoneStillPhotoReceived(const QImage &image);

protected:
    void changeEvent(QEvent *e) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void updateSuggestions();
    void onCompletionActivated(const QModelIndex &index);
    void onAddClicked();

private:
    void holdScanForChoice(const QVector<ScanCandidate> &candidates, const QImage &photo,
                           const View::ScanTarget &target, const QJsonObject &phoneScan);
    void showNextScanChoice();
    void languageChange();
    void populateColorsForItem(const BrickLink::Item *item);
    void showHoverPreview(const BrickLink::Item *item, const BrickLink::Color *color, const QPoint &globalPos);
    void hideHoverPreview();
    void dismissSuggestions();
    QIcon itemThumbnailIcon(const BrickLink::Item *item, const BrickLink::Color *color);
    void rememberQuickAddHistory(const BrickLink::Item *item, const BrickLink::Color *color);
    void publishPhoneColorSync(bool ok = true, const QString &bannerText = QString());
    void updateAddEnabled();
    void showStatus(const QString &text, int durationMs = 3500);
#if defined(BS_HAS_PHONE_CAMERA)
    void scanPhoneImage(const QImage &image);
    void scanPhoneImageWithFallback(const QImage &image, const QImage &fullFrame);
    void handlePhoneClientImage(const QImage &image, const QImage &fullFrame,
                                const QString &clientScan, bool deferred);
    void handlePhoneFullFrame(const QString &clientScan, const QImage &image);
    void handlePhoneDrawerCode(const QString &code);
    void handlePhoneAction(const QString &action, int colorId);
    void pushPhoneFeedback(const QJsonObject &obj);
    void publishPhoneInventory(bool details = true);
    QString drawerLookAlikeWarning(const BrickLink::Lot *lot) const;
    void setPhoneStatus(const QString &text, bool error = false);
    void syncPhoneRelayConnection();
#endif
    const BrickLink::Item *resolveCurrentInput();

    // Database updates: no Item or Color pointer may survive those
    bool isDatabaseResetting() const;
    void dropDatabasePointers();
    void restoreDatabasePointers();

    QPointer<View> m_view;
    const BrickLink::Item *m_currentItem = nullptr;
    uint m_lastColorId = 11; // Black default
    bool m_quickAddShowAllColors = false;
    bool m_showingQuickAddHistory = false;
    QFrame *m_hoverPreview = nullptr;
    bool m_popupGuardActive = false;
    QLabel *m_hoverImage = nullptr;
    QLabel *m_hoverText = nullptr;
    const BrickLink::Item *m_hoverItem = nullptr;
    const BrickLink::Color *m_hoverColor = nullptr;

    QLineEdit *m_drawerEdit = nullptr;
    QToolButton *m_newDrawerButton = nullptr;
    QFrame *m_drawerDivider = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QToolButton *m_recentDropdownBtn = nullptr;
    QStandardItemModel *m_completerModel = nullptr;
    QCompleter *m_completer = nullptr;
    QTimer *m_searchTimer = nullptr;

    QComboBox *m_colorCombo = nullptr;
    QSpinBox *m_qtySpin = nullptr;
    QComboBox *m_condCombo = nullptr;
    QCheckBox *m_mergeCheck = nullptr;
    QPushButton *m_addButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_statusTimer = nullptr;

    QFrame *m_rightDivider = nullptr;
    QToolButton *m_addDockButton = nullptr;
    QToolButton *m_scanButton = nullptr;

    bool m_updatingSearchText = false;
    bool m_statusIsError = false;
    bool m_compactCockpitMode = false;
    bool m_autoAddOnScan = false;
    QVector<ScanCandidate> m_lastCandidates;
    QImage m_lastScanPhoto;
    int m_activeCandidateIndex = -1;
    bool m_lastScanWasAutoAdded = false; // View::lastPhoneScanLot() has the lot
    QHash<uint, QImage> m_phoneScanImages;
    QHash<uint, QImage> m_phoneScanFallbacks;
    QHash<uint, QString> m_phoneScanClients;
    QSet<uint> m_deferredPhoneScans;
    QString m_incomingPhoneClient;
    bool m_incomingPhoneDeferred = false;
    struct PhoneFullFrameWait {
        QImage crop;
        View::ScanTarget target;
        bool multipart = false;
    };
    QHash<QString, PhoneFullFrameWait> m_phoneFullFrameWaits;
    QSet<uint> m_phoneScanRetried;
    QHash<uint, View::ScanTarget> m_phoneScanTargets;
    QVector<QMetaObject::Connection> m_modelConns;
    SavedItem m_savedCurrentItem;
    DatabaseResetGuard *m_resetGuard = nullptr;

#if defined(BS_HAS_PHONE_CAMERA)
    Scanner::PhoneCameraServer *m_phoneCamera = nullptr;
#if defined(BS_HAS_PHONE_RELAY)
    Scanner::PhoneCameraRelayClient *m_phoneRelay = nullptr;
#endif
    QPointer<PhoneCameraDialog> m_phoneCameraDialog;
    bool m_interactiveDrawerVerify = true;
    QSet<uint> m_phoneScanIds;
    QToolButton *m_phoneButton = nullptr;
    bool m_phoneConnected = false;
    QString m_phoneStatus;
    bool m_phoneStatusError = false;
#endif
};
