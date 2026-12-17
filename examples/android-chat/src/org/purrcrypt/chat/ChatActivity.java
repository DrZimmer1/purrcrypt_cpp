package org.purrcrypt.chat;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Intent;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.ArrayAdapter;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONObject;
import org.purrcrypt.PurrCrypt;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.security.SecureRandom;
import java.time.Instant;
import java.util.Base64;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public final class ChatActivity extends Activity {
    private static final String ENDPOINT = "https://example.invalid/purrcrypt/chat.php";
    private static final String PROTOCOL = "purrcrypt-chat-lab/1";
    private static final int OPEN_INVITE = 10;
    private static final int SAVE_LOG = 11;
    private static final int MAX_TEXT = 2048;
    private static final int MAX_CIPHER = 65536;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final SecureRandom random = new SecureRandom();
    private boolean busy;
    private boolean resumed;
    private boolean destroyed;
    private String status = "none";
    private Session session;  // Состояние криптографии используется только в worker.
    private TextView connection, error, server_fingerprint, client_fingerprint;
    private LinearLayout pair_panel, chat_panel, messages;
    private ScrollView history;
    private EditText invitation, input;
    private Spinner dialect;
    private Button join, send, import_invite, reset, export;
    private String pending_log;

    private static final class Session {
        String room, token, server_public, server_fingerprint, client_fingerprint;
        PurrCrypt.KeyPair keys;
        JSONObject handshake = new JSONObject();
        JSONObject first_sent, first_received;
        int after;
    }

    private interface Operation { void run() throws Exception; }

    /*--------------------------------------------------*/
    // Простой нативный интерфейс; чат и сопряжение не мешают друг другу.
    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        getWindow().setStatusBarColor(Color.rgb(245, 243, 247));
        getWindow().setNavigationBarColor(Color.rgb(245, 243, 247));
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_LIGHT_STATUS_BAR | View.SYSTEM_UI_FLAG_LIGHT_NAVIGATION_BAR);
        LinearLayout root = column();
        root.setBackgroundColor(Color.rgb(245, 243, 247));
        root.setPadding(dp(16), dp(12), dp(16), dp(12));
        root.setOnApplyWindowInsetsListener((v, insets) -> {
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets bars = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.ime());
                v.setPadding(dp(16) + bars.left, dp(12) + bars.top, dp(16) + bars.right, dp(12) + bars.bottom);
            } else {
                v.setPadding(dp(16) + insets.getSystemWindowInsetLeft(), dp(12) + insets.getSystemWindowInsetTop(),
                    dp(16) + insets.getSystemWindowInsetRight(), dp(12) + insets.getSystemWindowInsetBottom());
            }
            return insets;
        });
        root.addView(label("PurrCrypt / chat lab", 23));
        connection = label("Нет подключения", 14); root.addView(connection);
        LinearLayout tabs = row();
        Button pair_tab = button("Ключи"), chat_tab = button("Чат"); export = button("Лог");
        tabs.addView(pair_tab, weighted());
        tabs.addView(chat_tab, weighted());
        tabs.addView(export, weighted());
        root.addView(tabs);
        pair_tab.setOnClickListener(v -> show_pair());
        chat_tab.setOnClickListener(v -> show_chat());
        export.setOnClickListener(v -> ask_export());
        pair_panel = column();
        ScrollView pair_scroll = new ScrollView(this);
        LinearLayout pair_content = column();
        pair_scroll.addView(pair_content);
        pair_panel.addView(pair_scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        pair_content.addView(label("Сопряжение", 18));
        pair_content.addView(label("Вставьте приглашение с PHP-страницы или откройте JSON-файл. После проверки сверяйте отпечатки на обоих экранах.", 14));
        invitation = new EditText(this); invitation.setHint("Приглашение JSON"); invitation.setTextSize(13);
        invitation.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        invitation.setMinLines(3);
        invitation.setMaxLines(6);
        pair_content.addView(invitation, new LinearLayout.LayoutParams(-1, -2));
        import_invite = button("Открыть файл"); join = button("Подключиться");
        pair_content.addView(import_invite);
        pair_content.addView(join);
        import_invite.setOnClickListener(v -> choose_invite());
        join.setOnClickListener(v -> start_pairing());
        pair_content.addView(label("PHP / SHA-256", 13)); server_fingerprint = label("—", 13); server_fingerprint.setTextIsSelectable(true); pair_content.addView(server_fingerprint);
        pair_content.addView(label("Android / SHA-256", 13)); client_fingerprint = label("—", 13); client_fingerprint.setTextIsSelectable(true); pair_content.addView(client_fingerprint);
        reset = button("Сбросить подключение"); pair_content.addView(reset); reset.setOnClickListener(v -> reset_connection());
        pair_content.addView(label("Ключи и история живут только в памяти приложения. После закрытия процесса создайте новое приглашение.", 13));
        root.addView(pair_panel, new LinearLayout.LayoutParams(-1, 0, 1));
        chat_panel = column();
        history = new ScrollView(this);
        messages = column();
        history.addView(messages);
        chat_panel.addView(history, new LinearLayout.LayoutParams(-1, 0, 1));
        input = new EditText(this); input.setHint("Hello, world!"); input.setInputType(InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE); input.setMaxLines(4);
        chat_panel.addView(input, new LinearLayout.LayoutParams(-1, -2));
        LinearLayout compose = row();
        dialect = new Spinner(this);
        ArrayAdapter<String> adapter = new ArrayAdapter<>(this, android.R.layout.simple_spinner_dropdown_item, new String[]{"Cat", "Dog"}); dialect.setAdapter(adapter);
        compose.addView(dialect, weighted()); send = button("Отправить"); compose.addView(send, weighted()); chat_panel.addView(compose);
        send.setOnClickListener(v -> send_message());
        root.addView(chat_panel, new LinearLayout.LayoutParams(-1, 0, 1));
        error = label("", 13); error.setTextColor(Color.rgb(137, 35, 49)); root.addView(error);
        setContentView(root);
        show_pair();
        refresh_controls();
    }

    private int dp(int value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    private LinearLayout column() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        return layout;
    }

    private LinearLayout row() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.HORIZONTAL);
        return layout;
    }

    private LinearLayout.LayoutParams weighted() {
        return new LinearLayout.LayoutParams(0, -2, 1);
    }

    private TextView label(String text, int size) {
        TextView view = new TextView(this);
        view.setText(text);
        view.setTextSize(size);
        view.setTextColor(Color.rgb(45, 41, 49));
        view.setPadding(0, dp(5), 0, dp(5));
        return view;
    }

    private Button button(String text) {
        Button view = new Button(this);
        view.setText(text);
        view.setAllCaps(false);
        return view;
    }

    private void show_pair() {
        pair_panel.setVisibility(View.VISIBLE);
        chat_panel.setVisibility(View.GONE);
    }

    private void show_chat() {
        pair_panel.setVisibility(View.GONE);
        chat_panel.setVisibility(View.VISIBLE);
    }

    /*--------------------------------------------------*/
    // Одна фоновая операция за раз; интерфейс не блокируется сетевыми запросами.
    private void task(Operation operation) { task(operation, true); }
    private void task(Operation operation, boolean clear_error) {
        if (busy || destroyed) return;
        busy = true; if (clear_error) error.setText(""); refresh_controls();
        worker.execute(() -> {
            try { operation.run(); }
            catch (Exception | LinkageError e) { ui(() -> error.setText(e.getMessage() == null ? e.getClass().getSimpleName() : e.getMessage())); }
            finally { ui(() -> { busy = false; refresh_controls(); }); }
        });
    }
    private void ui(Runnable action) { runOnUiThread(() -> { if (!destroyed) action.run(); }); }
    private void refresh_controls() {
        boolean idle = !busy && status.equals("none");
        join.setEnabled(idle);
        import_invite.setEnabled(idle);
        invitation.setEnabled(idle);
        send.setEnabled(!busy && status.equals("active")); export.setEnabled(!busy && !status.equals("none"));
        reset.setEnabled(!busy && !status.equals("none"));
    }
    private void set_status(String value) {
        String old = status;
        status = value;
        switch (value) {
            case "review": connection.setText("Сверьте отпечатки и подтвердите на PHP-странице"); break;
            case "active": connection.setText("Соединение установлено"); if (!old.equals("active")) show_chat(); break;
            case "none": connection.setText("Нет подключения"); break;
            default: connection.setText("Состояние: " + value); break;
        }
        refresh_controls();
    }

    /*--------------------------------------------------*/
    // Приглашение читается только через системный выбор файла.
    private void choose_invite() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*"); startActivityForResult(intent, OPEN_INVITE);
    }
    @Override protected void onActivityResult(int request, int result, Intent data) {
        super.onActivityResult(request, result, data);
        if (result != RESULT_OK || data == null || data.getData() == null) { if (request == SAVE_LOG) pending_log = null; return; }
        if (request == OPEN_INVITE) {
            try (InputStream in = getContentResolver().openInputStream(data.getData())) {
                invitation.setText(new String(read_bounded(in, 4096), StandardCharsets.UTF_8));
            } catch (Exception e) { error.setText("Не удалось открыть приглашение: " + e.getMessage()); }
        } else if (request == SAVE_LOG && pending_log != null) {
            try (OutputStream out = getContentResolver().openOutputStream(data.getData(), "wt")) {
                if (out == null) throw new IllegalStateException("No output stream");
                out.write(pending_log.getBytes(StandardCharsets.UTF_8)); error.setText("Лог сохранён");
            } catch (Exception e) { error.setText("Не удалось сохранить лог: " + e.getMessage()); }
            finally { pending_log = null; }
        }
    }
    private void reset_connection() {
        new AlertDialog.Builder(this).setMessage("Удалить локальные ключи и историю? Для повторного подключения нужно новое приглашение.")
            .setNegativeButton("Отмена", null).setPositiveButton("Сбросить", (d, w) -> task(() -> {
                session = null; ui(() -> { invitation.setText(""); server_fingerprint.setText("—"); client_fingerprint.setText("—"); messages.removeAllViews(); input.setText(""); set_status("none"); show_pair(); });
            })).show();
    }

    private static JSONObject object(Object... fields) throws Exception {
        JSONObject result = new JSONObject();
        for (int i = 0; i < fields.length; i += 2) result.put((String) fields[i], fields[i + 1]);
        return result;
    }
    private static String hex(byte[] data) {
        StringBuilder value = new StringBuilder(data.length * 2);
        for (byte b : data) value.append(String.format(Locale.ROOT, "%02x", b & 255));
        return value.toString();
    }
    private String nonce() { byte[] data = new byte[32]; random.nextBytes(data); return hex(data); }
    private static String fingerprint(String key) throws Exception {
        byte[] raw = Base64.getDecoder().decode(key);
        if (raw.length != 33 || (raw[0] != 2 && raw[0] != 3) || !Base64.getEncoder().encodeToString(raw).equals(key)) throw new IllegalArgumentException("Некорректный публичный ключ");
        return hex(MessageDigest.getInstance("SHA-256").digest(raw)).toUpperCase(Locale.ROOT);
    }
    private static String decode_text(byte[] data) throws Exception { return StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(data)).toString(); }
    private static void require(boolean condition, String message) { if (!condition) throw new IllegalArgumentException(message); }

    /*--------------------------------------------------*/
    // TLS использует системное хранилище доверия; редиректы не разрешены.
    private static JSONObject api(JSONObject body) throws Exception {
        body.put("role", "android");
        HttpURLConnection connection = (HttpURLConnection) new URL(ENDPOINT).openConnection();
        connection.setInstanceFollowRedirects(false);
        connection.setConnectTimeout(10000);
        connection.setReadTimeout(15000);
        connection.setRequestMethod("POST"); connection.setDoOutput(true); connection.setUseCaches(false);
        connection.setRequestProperty("Content-Type", "application/json; charset=UTF-8");
        connection.setRequestProperty("Accept", "application/json");
        byte[] request = body.toString().getBytes(StandardCharsets.UTF_8);
        connection.setFixedLengthStreamingMode(request.length);
        try {
            try (OutputStream out = connection.getOutputStream()) { out.write(request); }
            int code = connection.getResponseCode();
            if (code >= 300 && code < 400) throw new IllegalStateException("HTTP redirect blocked: " + code);
            String text;
            try (InputStream in = code >= 400 ? connection.getErrorStream() : connection.getInputStream()) { text = new String(read_bounded(in, 8000000), StandardCharsets.UTF_8); }
            JSONObject result;
            try { result = new JSONObject(text); } catch (Exception e) { throw new IllegalStateException("Сервер вернул не JSON, HTTP " + code); }
            if (code != 200 || !result.optBoolean("ok")) throw new IllegalStateException("HTTP " + code + ": " + result.optString("error", "Request failed"));
            return result.getJSONObject("data");
        } finally { connection.disconnect(); }
    }
    private static byte[] read_bounded(InputStream in, int limit) throws Exception {
        if (in == null) throw new IllegalStateException("Empty stream");
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        int count;
        while ((count = in.read(buffer)) != -1) { if (out.size() + count > limit) throw new IllegalArgumentException("Input too large"); out.write(buffer, 0, count); }
        return out.toByteArray();
    }
    private static JSONObject authenticated(Session current_session, String action) throws Exception { return object("action", action, "room", current_session.room, "token", current_session.token); }

    /*--------------------------------------------------*/
    // Два зашифрованных challenge доказывают владение обоими приватными ключами.
    private void start_pairing() {
        final String raw = invitation.getText().toString();
        task(() -> {
            JSONObject invite = new JSONObject(raw.startsWith("\uFEFF") ? raw.substring(1) : raw);
            require(PROTOCOL.equals(invite.getString("protocol")), "Неизвестный протокол");
            require(ENDPOINT.equals(invite.getString("endpoint")), "Приглашение для другого сервера");
            Session current_session = new Session(); current_session.room = invite.getString("room");
            String secret = invite.getString("invite");
            require(current_session.room.matches("[0-9a-f]{32}") && secret.matches("[0-9a-f]{64}"), "Некорректное приглашение");
            current_session.server_public = invite.getString("serverPublic"); current_session.server_fingerprint = fingerprint(current_session.server_public);
            current_session.keys = PurrCrypt.generate_key_pair();
            current_session.client_fingerprint = fingerprint(current_session.keys.public_key);
            String started_at = Instant.now().toString();
            String client_nonce = nonce();
            String hello = PurrCrypt.encrypt(object("type", "hello", "room", current_session.room, "public", current_session.keys.public_key, "nonce", client_nonce).toString().getBytes(StandardCharsets.UTF_8), current_session.server_public, PurrCrypt.Dialect.CAT);
            JSONObject reply = api(object("action", "join", "room", current_session.room, "invite", secret, "public", current_session.keys.public_key, "proof", hello));
            require(current_session.server_fingerprint.equals(reply.getString("serverFingerprint")) && current_session.client_fingerprint.equals(reply.getString("clientFingerprint")), "Отпечатки не совпадают");
            String challenge = reply.getString("challenge"); require(challenge.length() <= MAX_CIPHER, "Challenge too large");
            JSONObject decoded = new JSONObject(decode_text(PurrCrypt.decrypt(challenge, current_session.keys.private_key)));
            require("challenge".equals(decoded.getString("type")) && current_session.room.equals(decoded.getString("room")) && client_nonce.equals(decoded.getString("echo")) && current_session.server_public.equals(decoded.getString("public")), "Не совпал challenge сервера");
            String server_nonce = decoded.getString("nonce"); require(server_nonce.matches("[0-9a-f]{64}"), "Invalid challenge");
            current_session.token = reply.getString("token"); require(current_session.token.matches("[0-9a-f]{64}"), "Invalid session token");
            String proof = PurrCrypt.encrypt(object("type", "confirm", "room", current_session.room, "nonce", server_nonce).toString().getBytes(StandardCharsets.UTF_8), current_session.server_public, PurrCrypt.Dialect.DOG);
            JSONObject confirmed = api(authenticated(current_session, "confirm").put("proof", proof));
            require("review".equals(confirmed.getString("status")), "Unexpected handshake state");
            current_session.handshake = object("helloCipher", hello, "challengeCipher", challenge, "confirmCipher", proof, "serverChallengeVerified", true, "confirmationAccepted", true, "startedAt", started_at, "confirmedAt", Instant.now().toString());
            session = current_session;
            ui(() -> { invitation.setText(""); server_fingerprint.setText(current_session.server_fingerprint); client_fingerprint.setText(current_session.client_fingerprint); set_status("review"); });
        });
    }

    /*--------------------------------------------------*/
    // Отправляем шифротекст, открытое сообщение остаётся локальным.
    private void send_message() {
        String plain = input.getText().toString();
        byte[] bytes = plain.getBytes(StandardCharsets.UTF_8);
        if (bytes.length == 0 || bytes.length > MAX_TEXT) { error.setText("Сообщение должно занимать 1–2048 байтов UTF-8"); return; }
        PurrCrypt.Dialect mode = dialect.getSelectedItemPosition() == 0 ? PurrCrypt.Dialect.CAT : PurrCrypt.Dialect.DOG;
        task(() -> {
            Session current_session = session; require(current_session != null, "Нет подключения");
            String cipher = PurrCrypt.encrypt(bytes, current_session.server_public, mode);
            require(cipher.length() <= MAX_CIPHER, "Ciphertext too large");
            JSONObject response = api(authenticated(current_session, "send").put("cipher", cipher).put("dialect", mode.name().toLowerCase(Locale.ROOT)));
            JSONObject record = object("id", response.getInt("id"), "from", "android", "at", response.getString("at"), "dialect", response.getString("dialect"), "plain", plain, "cipher", cipher);
            if (current_session.first_sent == null) current_session.first_sent = record;
            ui(() -> { if (input.getText().toString().equals(plain)) input.setText(""); append_message(record, plain, true); });
        });
    }

    /*--------------------------------------------------*/
    // Поллинг возвращает только новые серверные пакеты; расшифровка выполняется JNI.
    private void poll_messages() throws Exception {
        Session current_session = session;
        if (current_session == null) return;
        JSONObject response = api(authenticated(current_session, "poll").put("after", current_session.after));
        String state = response.getString("status");
        require(current_session.server_fingerprint.equals(response.getString("serverFingerprint")) && current_session.client_fingerprint.equals(response.getString("clientFingerprint")), "Ключи комнаты изменились");
        if (state.equals("active") && !current_session.handshake.optBoolean("approved")) {
            current_session.handshake.put("approved", true);
            current_session.handshake.put("approvalSeenAt", Instant.now().toString());
        }
        ui(() -> set_status(state));
        JSONArray list = response.getJSONArray("messages");
        for (int i = 0; i < list.length(); i++) {
            JSONObject message = list.getJSONObject(i);
            int id = message.getInt("id");
            require(id > current_session.after && "php".equals(message.getString("from")), "Invalid message sequence");
            String cipher = message.getString("cipher"); require(cipher.length() <= MAX_CIPHER, "Ciphertext too large");
            byte[] decoded = PurrCrypt.decrypt(cipher, current_session.keys.private_key); require(decoded.length <= MAX_TEXT, "Message too large");
            String plain = decode_text(decoded); message.put("plain", plain);
            if (current_session.first_received == null) current_session.first_received = message;
            current_session.after = id;
            ui(() -> append_message(message, plain, false));
        }
    }
    private final Runnable poll = new Runnable() {
        @Override public void run() {
            if (!resumed || destroyed) return;
            if (!busy && !status.equals("none")) task(() -> poll_messages(), false);
            handler.postDelayed(this, 2000);
        }
    };
    @Override protected void onResume() { super.onResume(); resumed = true; handler.removeCallbacks(poll); handler.postDelayed(poll, 500); }
    @Override protected void onPause() { resumed = false; handler.removeCallbacks(poll); super.onPause(); }
    @Override protected void onDestroy() { destroyed = true; handler.removeCallbacksAndMessages(null); worker.shutdownNow(); super.onDestroy(); }

    private void append_message(JSONObject message, String plain, boolean outgoing) {
        TextView meta = label("#" + message.optInt("id") + " · " + (outgoing ? "Android → PHP" : "PHP → Android") + " · " + message.optString("dialect"), 12);
        meta.setGravity(outgoing ? Gravity.END : Gravity.START);
        messages.addView(meta);
        TextView body = label(plain, 16);
        body.setTextIsSelectable(true);
        body.setGravity(outgoing ? Gravity.END : Gravity.START);
        body.setPadding(dp(12), dp(10), dp(12), dp(10));
        body.setBackgroundColor(outgoing ? Color.rgb(231, 224, 239) : Color.WHITE);
        messages.addView(body, new LinearLayout.LayoutParams(-1, -2));
        history.post(() -> history.fullScroll(View.FOCUS_DOWN));
    }

    /*--------------------------------------------------*/
    // Лог не содержит приглашения, токена или приватных ключей.
    private void ask_export() {
        new AlertDialog.Builder(this).setMessage("Лог включает открытый текст первого сообщения каждого направления. Сохранить?")
            .setNegativeButton("Отмена", null).setPositiveButton("Сохранить", (d, w) -> task(() -> {
                Session current_session = session; require(current_session != null, "Нет подключения");
                JSONArray pair = new JSONArray();
                if (current_session.first_sent != null) pair.put(current_session.first_sent);
                if (current_session.first_received != null) pair.put(current_session.first_received);
                JSONObject log = object("protocol", PROTOCOL, "side", "android", "room", current_session.room, "handshake", current_session.handshake, "serverPublic", current_session.server_public,
                    "serverFingerprint", current_session.server_fingerprint, "clientPublic", current_session.keys.public_key, "clientFingerprint", current_session.client_fingerprint, "messages", pair);
                String content = log.toString(2);
                ui(() -> { pending_log = content; Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT); intent.addCategory(Intent.CATEGORY_OPENABLE);
                    intent.setType("application/json"); intent.putExtra(Intent.EXTRA_TITLE, "purrcrypt-android-log.json"); startActivityForResult(intent, SAVE_LOG); });
            })).show();
    }
}
