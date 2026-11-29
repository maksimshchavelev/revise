// Copyright (C) 2026 Maksim Shchavelev <maksimshchavelev@gmail.com>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "utils/Android.hpp" // for header
#include <QFile>             // for QFile

#ifdef Q_OS_ANDROID
#include <QCoreApplication> // for QCoreApplication
#include <QJniEnvironment>  // for QJniEnvironment
#include <QJniObject>       // for QJniObject
#endif

namespace utils {

#ifdef Q_OS_ANDROID

namespace {

/**
 * @brief Creates a Java Uri object from a Qt URL.
 */
QJniObject create_content_uri(const QUrl& source_url) {
    const QJniObject java_url = QJniObject::fromString(source_url.toString(QUrl::FullyEncoded));

    return QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;", java_url.object<jstring>());
}

/**
 * @brief Retrieves the Android ContentResolver.
 */
QJniObject get_content_resolver() {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();

    if (!context.isValid()) {
        return {};
    }

    return context.callObjectMethod("getContentResolver", "()Landroid/content/ContentResolver;");
}

} // namespace

#endif

// Public method
std::expected<QString, QString> Android::get_content_uri_display_name(const QUrl& source_url) {
#ifndef Q_OS_ANDROID
    Q_UNUSED(source_url);
    return std::unexpected(QStringLiteral("Android::get_content_uri_display_name() is only available on Android"));
#else
    if (source_url.scheme().compare(QStringLiteral("content"), Qt::CaseInsensitive) != 0) {
        return std::unexpected(QStringLiteral("The provided URL is not a content URI"));
    }

    const QJniObject resolver = get_content_resolver();

    if (!resolver.isValid()) {
        return std::unexpected(QStringLiteral("Failed to obtain Android ContentResolver"));
    }

    const QJniObject uri = create_content_uri(source_url);

    if (!uri.isValid()) {
        return std::unexpected(QStringLiteral("Failed to create Android Uri"));
    }

    QJniEnvironment env;

    if (!env.isValid()) {
        return std::unexpected(QStringLiteral("Failed to obtain JNI environment"));
    }

    jclass string_class = env->FindClass("java/lang/String");

    if (!string_class) {
        env->ExceptionClear();
        return std::unexpected(QStringLiteral("Failed to find java.lang.String"));
    }

    jobjectArray projection = env->NewObjectArray(1, string_class, nullptr);
    env->DeleteLocalRef(string_class);

    if (!projection) {
        env->ExceptionClear();
        return std::unexpected(QStringLiteral("Failed to allocate SAF query projection"));
    }

    const QJniObject column_name = QJniObject::fromString(QStringLiteral("_display_name"));

    env->SetObjectArrayElement(projection, 0, column_name.object<jstring>());

    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        env->DeleteLocalRef(projection);
        return std::unexpected(QStringLiteral("Failed to initialize SAF query projection"));
    }

    const QJniObject cursor = resolver.callObjectMethod(
        "query",
        "(Landroid/net/Uri;[Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;Ljava/lang/String;)Landroid/database/Cursor;",
        uri.object<jobject>(),
        projection,
        static_cast<jstring>(nullptr),
        static_cast<jobjectArray>(nullptr),
        static_cast<jstring>(nullptr));

    env->DeleteLocalRef(projection);

    if (!cursor.isValid()) {
        return std::unexpected(QStringLiteral("ContentResolver::query() returned an invalid Cursor"));
    }

    if (!cursor.callMethod<jboolean>("moveToFirst", "()Z")) {
        cursor.callMethod<void>("close", "()V");
        return std::unexpected(QStringLiteral("The selected SAF document has no metadata"));
    }

    const jint column_index = cursor.callMethod<jint>("getColumnIndex", "(Ljava/lang/String;)I", column_name.object<jstring>());

    if (column_index < 0) {
        cursor.callMethod<void>("close", "()V");
        return std::unexpected(QStringLiteral("SAF document name column was not found"));
    }

    const QJniObject java_display_name = cursor.callObjectMethod("getString", "(I)Ljava/lang/String;", column_index);

    cursor.callMethod<void>("close", "()V");

    if (!java_display_name.isValid()) {
        return std::unexpected(QStringLiteral("Failed to retrieve SAF document display name"));
    }

    const QString display_name = java_display_name.toString();

    if (display_name.isEmpty()) {
        return std::unexpected(QStringLiteral("SAF document has an empty display name"));
    }

    return display_name;
#endif
}

// Public method
std::expected<void, QString> Android::copy_content_uri_to_local_file(const QUrl& source_url, const QString& destination_path) {
#ifndef Q_OS_ANDROID
    Q_UNUSED(source_url);
    Q_UNUSED(destination_path);
    return std::unexpected(QStringLiteral("Android::copy_content_uri_to_local_file() is only available on Android"));
#else
    if (source_url.scheme().compare(QStringLiteral("content"), Qt::CaseInsensitive) != 0) {
        return std::unexpected(QStringLiteral("The provided URL is not a content URI"));
    }

    const QJniObject resolver = get_content_resolver();

    if (!resolver.isValid()) {
        return std::unexpected(QStringLiteral("Failed to obtain Android ContentResolver"));
    }

    const QJniObject uri = create_content_uri(source_url);

    if (!uri.isValid()) {
        return std::unexpected(QStringLiteral("Failed to create Android Uri"));
    }

    const QJniObject input_stream =
        resolver.callObjectMethod("openInputStream", "(Landroid/net/Uri;)Ljava/io/InputStream;", uri.object<jobject>());

    if (!input_stream.isValid()) {
        return std::unexpected(QStringLiteral("ContentResolver::openInputStream() returned an invalid stream"));
    }

    QFile output(destination_path);

    if (!output.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        input_stream.callMethod<void>("close", "()V");

        return std::unexpected(QString("Failed to open destination file '%1': %2").arg(destination_path, output.errorString()));
    }

    QJniEnvironment env;

    if (!env.isValid()) {
        input_stream.callMethod<void>("close", "()V");
        output.close();
        QFile::remove(destination_path);

        return std::unexpected(QStringLiteral("Failed to obtain JNI environment"));
    }

    constexpr jint buffer_size = 64 * 1024;

    jbyteArray buffer = env->NewByteArray(buffer_size);

    if (!buffer) {
        env->ExceptionClear();
        input_stream.callMethod<void>("close", "()V");
        output.close();
        QFile::remove(destination_path);

        return std::unexpected(QStringLiteral("Failed to allocate JNI input buffer"));
    }

    const auto fail = [&](QString message) -> std::expected<void, QString> {
        input_stream.callMethod<void>("close", "()V");
        env->DeleteLocalRef(buffer);
        output.close();
        QFile::remove(destination_path);

        return std::unexpected(std::move(message));
    };

    while (true) {
        const jint bytes_read = input_stream.callMethod<jint>("read", "([B)I", buffer);

        if (bytes_read < 0) {
            break;
        }

        if (bytes_read == 0) {
            continue;
        }

        jbyte* data = env->GetByteArrayElements(buffer, nullptr);

        if (!data) {
            return fail(QStringLiteral("Failed to access JNI input buffer"));
        }

        qint64 offset = 0;

        while (offset < bytes_read) {
            const qint64 bytes_written = output.write(reinterpret_cast<const char*>(data) + offset, bytes_read - offset);

            if (bytes_written <= 0) {
                break;
            }

            offset += bytes_written;
        }

        env->ReleaseByteArrayElements(buffer, data, JNI_ABORT);

        if (offset != bytes_read) {
            return fail(QString("Failed to write destination file '%1': %2").arg(destination_path, output.errorString()));
        }
    }

    input_stream.callMethod<void>("close", "()V");
    env->DeleteLocalRef(buffer);

    if (!output.flush()) {
        output.close();
        QFile::remove(destination_path);

        return std::unexpected(QString("Failed to flush destination file '%1': %2").arg(destination_path, output.errorString()));
    }

    output.close();

    return {};
#endif
}

} // namespace utils
