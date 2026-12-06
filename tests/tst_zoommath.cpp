#include <QtTest>

#include "zoommath.h"

using namespace QVZoom;

class ZoomMathTests : public QObject
{
    Q_OBJECT

private slots:
    void minimumKeepsOnePixel();
    void clampsToRange();
    void stepNeverReverses();
    void stepIsFivePercentAtNormalLevels();
    void stepChangesPercentageByAtLeastOnePoint();
    void stepsAreSymmetric();
    void fractionalSteps();
    void preferredLevels();
    void fitLeavesMargin();
    void fitDoesNotUpscaleInWindow();
    void fitIgnoresCroppedSide();
    void constrainCentresSmallImage();
    void constrainFollowsAnchorWithoutGaps();
    void formatsPercentLikeEog();
    void parsesPercentLikeEog();
};

void ZoomMathTests::minimumKeepsOnePixel()
{
    QCOMPARE(minimumZoomFor(QSize(4000, 3000)), minZoom);
    // A 10 px tall strip may not go below 1/10 = 10%.
    QCOMPARE(minimumZoomFor(QSize(5000, 10)), 0.1);
    QCOMPARE(minimumZoomFor(QSize()), minZoom);
}

void ZoomMathTests::clampsToRange()
{
    const QSize image(4000, 3000);
    QCOMPARE(clampedTarget(1.0, 50.0, image), maxZoom);
    QCOMPARE(clampedTarget(0.05, 0.001, image), minZoom);
    QCOMPARE(clampedTarget(1.0, 2.0, image), 2.0);
}

void ZoomMathTests::stepNeverReverses()
{
    const QSize strip(5000, 10);
    // Current level is below the strip's minimum (10%): zooming out must not jump in...
    QCOMPARE(clampedTarget(0.05, 0.04, strip), 0.05);
    // ...but zooming in from there still works.
    QCOMPARE(clampedTarget(0.05, 0.06, strip), 0.1);
    QCOMPARE(clampedTarget(0.12, 0.15, strip), 0.15);
    // Already above the maximum: zooming in stays put.
    QCOMPARE(clampedTarget(25.0, 26.0, QSize(100, 100)), 25.0);
}

void ZoomMathTests::stepIsFivePercentAtNormalLevels()
{
    QCOMPARE(stepFactor(1.0), 1.05);
    QCOMPARE(stepFactor(0.5), 1.05);
    QCOMPARE(stepFactor(20.0), 1.05);
}

void ZoomMathTests::stepChangesPercentageByAtLeastOnePoint()
{
    // At 10% a 5% step would be only half a percentage point, so it is raised to 11%.
    QVERIFY(qFuzzyCompare(steppedZoom(0.10, 1), 0.11));
    QVERIFY(qFuzzyCompare(steppedZoom(0.02, 1), 0.03));
    // eog takes the floor at the current level for zooming out too.
    QVERIFY(qFuzzyCompare(steppedZoom(0.11, -1), 0.11 * 0.11 / 0.12));
}

void ZoomMathTests::stepsAreSymmetric()
{
    // Where the floor does not apply, one step in and one out returns to the same level.
    const qreal in = steppedZoom(1.0, 1);
    QVERIFY(qFuzzyCompare(steppedZoom(in, -1), 1.0));
}

void ZoomMathTests::fractionalSteps()
{
    QVERIFY(qFuzzyCompare(steppedZoom(1.0, 0.5), std::sqrt(1.05)));
    QVERIFY(qFuzzyCompare(steppedZoom(1.0, 2), 1.05 * 1.05));
    QCOMPARE(steppedZoom(1.0, 0), 1.0);
    // A bigger multiplier (a user setting) is respected.
    QVERIFY(qFuzzyCompare(steppedZoom(1.0, 1, 1.25), 1.25));
}

void ZoomMathTests::preferredLevels()
{
    QCOMPARE(nextPreferredLevel(1.0), 1 / 0.75);
    QCOMPARE(nextPreferredLevel(0.9), 1.0);
    QCOMPARE(previousPreferredLevel(1.0), 1.0 / 1.5);
    QCOMPARE(previousPreferredLevel(1.01), 1.0);
    QCOMPARE(nextPreferredLevel(20.0), 20.0);
    QCOMPARE(previousPreferredLevel(0.01), 0.01);
    QCOMPARE(previousPreferredLevel(0.005), 0.005);
}

void ZoomMathTests::fitLeavesMargin()
{
    // 4000x3000 in 1000x800: width limits, 95% of 1000 / 4000.
    QVERIFY(qFuzzyCompare(fitZoom(QSizeF(4000, 3000), QSizeF(1000, 800), fitMargin, false),
                          fitMargin * 1000 / 4000));
    // Tall image: height limits.
    QVERIFY(qFuzzyCompare(fitZoom(QSizeF(1000, 4000), QSizeF(1000, 800), fitMargin, false),
                          fitMargin * 800 / 4000));
    // A huge image is kept at 2%, like eog's fit.
    QCOMPARE(fitZoom(QSizeF(200000, 100), QSizeF(1000, 800), fitMargin, false), minZoom);
}

void ZoomMathTests::fitDoesNotUpscaleInWindow()
{
    QCOMPARE(fitZoom(QSizeF(200, 100), QSizeF(1000, 800), fitMargin, false), 1.0);
    QVERIFY(qFuzzyCompare(fitZoom(QSizeF(200, 100), QSizeF(1000, 800), fitMargin, true),
                          fitMargin * 1000 / 200));
    // A margin below 1 shrinks an image that would otherwise just fit.
    QVERIFY(fitZoom(QSizeF(980, 100), QSizeF(1000, 800), 0.95, false) < 1.0);
    // eog's fit has no margin: an image that fits is shown at actual size.
    QCOMPARE(fitMargin, 1.0);
    QCOMPARE(fitZoom(QSizeF(1000, 100), QSizeF(1000, 800), fitMargin, false), 1.0);
}

void ZoomMathTests::fitIgnoresCroppedSide()
{
    QVERIFY(qFuzzyCompare(fitZoom(QSizeF(0, 4000), QSizeF(1000, 800), fitMargin, false),
                          fitMargin * 800 / 4000));
    QCOMPARE(fitZoom(QSizeF(0, 0), QSizeF(1000, 800), fitMargin, false), 1.0);
}

void ZoomMathTests::constrainCentresSmallImage()
{
    QCOMPARE(constrainedImageStart(400, 1000, -500), 300.0);
    QCOMPARE(constrainedImageStart(1000, 1000, 37), 0.0);
}

void ZoomMathTests::constrainFollowsAnchorWithoutGaps()
{
    // Anchor keeps the image start where it was asked for...
    QCOMPARE(constrainedImageStart(3000, 1000, -800), -800.0);
    // ...but the left edge cannot come inside the view...
    QCOMPARE(constrainedImageStart(3000, 1000, 50), 0.0);
    // ...and neither can the right edge.
    QCOMPARE(constrainedImageStart(3000, 1000, -2500), -2000.0);
}

void ZoomMathTests::formatsPercentLikeEog()
{
    QCOMPARE(formatPercent(1.0), QString("100%"));
    QCOMPARE(formatPercent(1.0 / 3), QString("33%"));
    QCOMPARE(formatPercent(1 / 0.75), QString("133%"));
    QCOMPARE(formatPercent(20.0), QString("2000%"));
    // Half up, as floor (zoom * 100 + 0.5).
    QCOMPARE(formatPercent(0.125), QString("13%"));
    QCOMPARE(formatPercent(0.304), QString("30%"));
    QCOMPARE(formatPercent(0.306), QString("31%"));
}

void ZoomMathTests::parsesPercentLikeEog()
{
    qreal zoom = -1;
    QVERIFY(parsePercent("150", &zoom));
    QCOMPARE(zoom, 1.5);
    QVERIFY(parsePercent("150%", &zoom));
    QCOMPARE(zoom, 1.5);
    QVERIFY(parsePercent(" 150 %", &zoom));
    QCOMPARE(zoom, 1.5);
    QVERIFY(parsePercent("12.5", &zoom));
    QCOMPARE(zoom, 0.125);
    QVERIFY(parsePercent("12,5", &zoom)); // g_strtod also reads the locale's separator
    QCOMPARE(zoom, 0.125);
    // eog accepts anything after a '%'.
    QVERIFY(parsePercent("150%x", &zoom));
    QCOMPARE(zoom, 1.5);
    // eog clamps to its range: 0, negatives and a bare "%" (read as 0) give 2%.
    QVERIFY(parsePercent("0", &zoom));
    QCOMPARE(zoom, minZoom);
    QVERIFY(parsePercent("-5", &zoom));
    QCOMPARE(zoom, minZoom);
    QVERIFY(parsePercent("%", &zoom));
    QCOMPARE(zoom, minZoom);
    QVERIFY(parsePercent("5000", &zoom));
    QCOMPARE(zoom, maxZoom);
    // Anything else puts the current value back.
    zoom = -1;
    QVERIFY(!parsePercent("", &zoom));
    QVERIFY(!parsePercent("   ", &zoom));
    QVERIFY(!parsePercent("abc", &zoom));
    QVERIFY(!parsePercent("150x", &zoom));
    QCOMPARE(zoom, -1.0);
}

QTEST_APPLESS_MAIN(ZoomMathTests)

#include "tst_zoommath.moc"
