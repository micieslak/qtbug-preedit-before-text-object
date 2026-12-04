// Minimal reproducer: preedit text right before an inline text object in a
// QML TextEdit isn't drawn, and the rest of the line is cut short.
//
//   preedit-repro                 interactive window
//   preedit-repro --grab <dir>    saves a screenshot per case to <dir> and exits

#include <QDir>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickTextDocument>
#include <QQuickWindow>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextObjectInterface>
#include <QTimer>

static constexpr int BoxObject = QTextFormat::UserObject + 1;

// An inline object drawn as a coloured box, like an emoji or a mention pill.
class BoxObjectHandler : public QObject, public QTextObjectInterface
{
    Q_OBJECT
    Q_INTERFACES(QTextObjectInterface)

public:
    using QObject::QObject;

    QSizeF intrinsicSize(QTextDocument*, int, const QTextFormat&) override
    {
        return {60, 22};
    }

    void drawObject(QPainter* painter, const QRectF& rect, QTextDocument*, int,
                    const QTextFormat&) override
    {
        painter->fillRect(rect, QColor(0x4360df));
    }
};

class Repro : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList cases MEMBER m_cases NOTIFY casesChanged)

public:
    // Fills the TextEdit's document:
    //   [box] after text XYZ
    //   [box][box] after text XYZ
    //   plain text after text XYZ
    void fill(QQuickItem* edit)
    {
        auto doc = edit->property("textDocument").value<QQuickTextDocument*>()->textDocument();
        doc->documentLayout()->registerHandler(BoxObject, new BoxObjectHandler(doc));

        // Each box gets its own format, the way distinct objects do: two
        // adjacent boxes with the same format would share one fragment.
        int boxId = 0;
        const auto box = [&boxId] {
            QTextCharFormat format;
            format.setObjectType(BoxObject);
            format.setProperty(QTextFormat::UserProperty, ++boxId);
            return format;
        };
        const QString object(QChar::ObjectReplacementCharacter);
        const QString tail = QStringLiteral(" after text XYZ");

        QTextCursor cursor(doc);
        const int lineStart = cursor.position();
        cursor.insertText(object, box());
        cursor.insertText(tail, QTextCharFormat());
        cursor.insertBlock();

        cursor.insertText(object, box());
        const int afterObject = cursor.position();
        cursor.insertText(object, box());
        cursor.insertText(tail, QTextCharFormat());
        cursor.insertBlock();

        cursor.insertText(QStringLiteral("plain"), QTextCharFormat());
        const int plainText = cursor.position();
        cursor.insertText(QStringLiteral(" text") + tail, QTextCharFormat());

        m_cases = {
            QVariantMap{{"name", "Before the box at line start (bug)"}, {"position", lineStart}, {"file", "1-line-start.png"}},
            QVariantMap{{"name", "Before a box after another box (bug)"}, {"position", afterObject}, {"file", "2-after-object.png"}},
            QVariantMap{{"name", "Inside plain text (works)"}, {"position", plainText}, {"file", "3-plain-text.png"}},
        };
    }

    // Sends `preedit` as the IME composition at `position`, with the cursor at
    // its end, the way Android keyboards send the word being typed. An empty
    // preedit clears the composition.
    Q_INVOKABLE void setPreedit(QQuickItem* edit, const QString& preedit, int position)
    {
        if (position >= 0)
            edit->setProperty("cursorPosition", position);
        QList<QInputMethodEvent::Attribute> attributes;
        if (!preedit.isEmpty())
            attributes.append({QInputMethodEvent::Cursor, int(preedit.size()), 1, QVariant()});
        QInputMethodEvent event(preedit, attributes);
        QCoreApplication::sendEvent(edit, &event);
    }

    QVariantList m_cases;

signals:
    void casesChanged();
};

static void grab(QQuickWindow* window, const QString& path)
{
    for (int i = 0; i < 5; ++i)
        QCoreApplication::processEvents();
    window->grabWindow().save(path);
    qInfo("saved %s", qPrintable(path));
}

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    Repro repro;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("repro", &repro);
    engine.loadFromModule("Repro", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    auto window = qobject_cast<QQuickWindow*>(engine.rootObjects().first());
    auto edit = window->findChild<QQuickItem*>("edit");
    repro.fill(edit);
    emit repro.casesChanged();

    const int grabIndex = app.arguments().indexOf("--grab");
    if (grabIndex < 0)
        return app.exec();

    const QDir dir(app.arguments().value(grabIndex + 1, "."));
    QTimer::singleShot(200, [&] {
        grab(window, dir.filePath("0-no-preedit.png"));
        for (const QVariant& entry : std::as_const(repro.m_cases)) {
            const QVariantMap c = entry.toMap();
            repro.setPreedit(edit, "", -1);
            repro.setPreedit(edit, "hello", c["position"].toInt());
            grab(window, dir.filePath(c["file"].toString()));
        }
        app.quit();
    });
    return app.exec();
}

#include "main.moc"
