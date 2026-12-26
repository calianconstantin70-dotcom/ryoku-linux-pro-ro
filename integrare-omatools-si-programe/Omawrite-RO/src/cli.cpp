#include "cli.h"

#include <QTextStream>

QString Cli::usage() {
    return QStringLiteral(
        "Utilizare: omawrite [FIȘIER]\n"
        "\n"
        "Deschide FIȘIER, un fișier Markdown, sau un document gol dacă lipsește.\n"
        "Omawrite este un program grafic și rămâne deschis până la închiderea ferestrei.\n"
        "\n"
        "Opțiuni:\n"
        "  -h, --help  Afișează acest mesaj și ieși\n");
}

std::optional<int> Cli::handleArguments(const QStringList &arguments) {
    if (arguments.size() < 2)
        return std::nullopt;

    const QString &first = arguments.at(1);
    if (first == QLatin1String("-h") || first == QLatin1String("--help")) {
        QTextStream(stdout) << usage();
        return 0;
    }

    return std::nullopt;
}

std::optional<int> Cli::handleArguments(int argc, char *argv[]) {
    QStringList arguments;
    arguments.reserve(argc);
    for (int index = 0; index < argc; ++index)
        arguments.append(QString::fromLocal8Bit(argv[index]));

    return handleArguments(arguments);
}
