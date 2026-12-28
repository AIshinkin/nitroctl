#include "backend.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

static QByteArray readValue(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readLine().trimmed() : QByteArray();
}

double Backend::parse(const QByteArray &raw, double maximum) {
    bool ok = false;
    double n = raw.toDouble(&ok);
    return ok && n >= 0 && n <= maximum ? n : -1;
}

static const QString control = "/sys/module/nitro_mode/parameters/mode";

void Backend::requestFan(bool maximum) {
    if (busy() || state.isEmpty() || (maximum && state!="idle")) return;
    error = false;
    auth.start("/usr/bin/pkexec", {"/usr/bin/tee", control});
    auth.write(maximum ? "max\n" : "auto\n");
    auth.closeWriteChannel();
    emit changed();
}

Backend::Backend(QObject *parent) : QObject(parent) {
    connect(&auth, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        error = code != 0 || status != QProcess::NormalExit;
        state = QString::fromLatin1(readValue(control));
        emit changed();
    });
    connect(&auth, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        error = true;
        emit changed();
    });
    timeout.setSingleShot(true);
    connect(&timeout, &QTimer::timeout, &smi, &QProcess::kill);
    connect(&smi, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        timeout.stop();
        const auto output = smi.readAllStandardOutput().trimmed();
        smi.readAllStandardError();
        record(code == 0 && status == QProcess::NormalExit ? parse(output, 130) : -1);
    });
    connect(&smi, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) { timeout.stop(); record(-1); }
    });
    connect(&timer, &QTimer::timeout, this, &Backend::poll);
    timer.start(2000);
    QTimer::singleShot(0, this, &Backend::poll);
}

Backend::~Backend() {
    smi.disconnect(this);
    if (smi.state() != QProcess::NotRunning) { smi.kill(); smi.waitForFinished(500); }
}

void Backend::poll() {
    if (smi.state() != QProcess::NotRunning) return;
    if (readValue("/sys/bus/pci/devices/0000:01:00.0/power/runtime_status") != "active") {
        record(-1);
        return;
    }
    timeout.start(1600);
    smi.start("/usr/bin/nvidia-smi", {"-i","0000:01:00.0","--query-gpu=temperature.gpu","--format=csv,noheader,nounits"});
}

void Backend::reset() {
    history = {};
    emit changed();
}

void Backend::record(double gpu) {
    state = QString::fromLatin1(readValue(control));
    double cpu = -1;
    QDir hw("/sys/class/hwmon");
    for (const auto &dir : hw.entryList({"hwmon*"}, QDir::Dirs)) {
        const auto base = hw.filePath(dir) + "/";
        if (readValue(base + "name") != "k10temp") continue;
        double raw = parse(readValue(base + "temp1_input"), 130000);
        if (raw > 0) cpu = raw / 1000;
    }
    QDir bus("/sys/bus/wmi/devices");
    auto nodes = bus.entryList({"7A4DDFE7-5B5D-40B4-8595-4408E0CC7F56-*"}, QDir::Dirs);
    auto fan = [&](const QString &file) {
        return nodes.isEmpty() ? -1.0 : parse(readValue(bus.filePath(nodes.first()+"/"+file)), 12000);
    };
    const auto now = QDateTime::currentDateTime();
    QVariantList row{cpu, gpu, fan("cpu_rpm"), fan("gpu_rpm"), now.toSecsSinceEpoch()};
    history.append(QVariant(row));
    while (!history.isEmpty() && history.first().toList().last().toLongLong() < now.toSecsSinceEpoch()-300)
        history.removeFirst();
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    path.clear();
    if (dir.mkpath(".")) {
        QFile log(dir.filePath(now.toString("yyyy-MM-dd")+".csv"));
        if (log.open(QIODevice::Append)) {
            QByteArray line;
            if (!log.size()) line = "time,cpu_C,gpu_C,cpu_rpm,gpu_rpm\n";
            line += now.toString(Qt::ISODate).toUtf8();
            for (int i=0; i<4; ++i) {
                line += ',';
                if (row[i].toDouble() >= 0) line += QByteArray::number(row[i].toDouble());
            }
            line += '\n';
            if (log.write(line) == line.size() && log.flush()) path = log.fileName();
        }
    }
    emit changed();
}
