#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantList>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList samples READ samples NOTIFY changed)
    Q_PROPERTY(QString mode READ mode NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool rejected READ rejected NOTIFY changed)
    Q_PROPERTY(QString logFile READ logFile NOTIFY changed)
public:
    explicit Backend(QObject *parent = nullptr);
    ~Backend() override;
    QVariantList samples() const { return history; }
    QString logFile() const { return path; }
    Q_INVOKABLE void reset();
    Q_INVOKABLE void requestFan(bool maximum);
    QString mode() const { return state; }
    bool busy() const { return auth.state() != QProcess::NotRunning; }
    bool rejected() const { return error; }
    static double parse(const QByteArray &raw, double maximum);
signals:
    void changed();
private:
    void poll();
    void record(double gpu);
    QTimer timer, timeout;
    QProcess smi, auth;
    QString state;
    bool error = false;
    QVariantList history;
    QString path;
};
