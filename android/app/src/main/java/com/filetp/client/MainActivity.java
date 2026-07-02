package com.filetp.client;

import android.app.Activity;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.OpenableColumns;
import android.view.View;
import android.widget.Button;
import android.widget.ScrollView;
import android.widget.TextView;
import android.Manifest;
import android.content.pm.PackageManager;
import android.os.Environment;
import android.media.MediaScannerConnection;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;

public class MainActivity extends Activity {

    private static final int PICK_FILE_REQUEST = 1;

    private TextView statusText;
    private TextView logText;
    private ScrollView logScroll;
    private Button discoverBtn;
    private Button sendBtn;
    private Button receiveBtn;
    private Handler mainHandler;

    static {
        System.loadLibrary("client_jni");
    }

    // JNI native methods
    public native String discoverServer();
    public native String sendFile(String filePath);
    public native String receiveFile(String saveDir);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        if (checkSelfPermission(Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, 2);
        }

        statusText = findViewById(R.id.status_text);
        logText = findViewById(R.id.log_text);
        logScroll = findViewById(R.id.log_scroll);
        discoverBtn = findViewById(R.id.btn_discover);
        sendBtn = findViewById(R.id.btn_send);
        receiveBtn = findViewById(R.id.btn_receive);
        mainHandler = new Handler(Looper.getMainLooper());

        sendBtn.setEnabled(false);
        receiveBtn.setEnabled(false);

        discoverBtn.setOnClickListener(v -> onDiscover());
        sendBtn.setOnClickListener(v -> onSendFile());
        receiveBtn.setOnClickListener(v -> onReceiveFile());
    }

    private void appendLog(String msg) {
        mainHandler.post(() -> {
            logText.append(msg + "\n");
            logScroll.post(() -> logScroll.fullScroll(View.FOCUS_DOWN));
        });
    }

    private void setStatus(String msg) {
        mainHandler.post(() -> statusText.setText(msg));
    }

    private void setButtonsEnabled(boolean enabled) {
        mainHandler.post(() -> {
            discoverBtn.setEnabled(enabled);
            sendBtn.setEnabled(enabled);
            receiveBtn.setEnabled(enabled);
        });
    }

    private void onDiscover() {
        setButtonsEnabled(false);
        setStatus("Discovering server...");
        appendLog("Sending UDP broadcast...");

        new Thread(() -> {
            String result = discoverServer();
            if (result != null) {
                setStatus("Server found: " + result);
                appendLog("Server discovered at " + result);
                mainHandler.post(() -> {
                    discoverBtn.setEnabled(true);
                    sendBtn.setEnabled(true);
                    receiveBtn.setEnabled(true);
                });
            } else {
                setStatus("Server not found");
                appendLog("Discovery timed out.");
                mainHandler.post(() -> discoverBtn.setEnabled(true));
            }
        }).start();
    }

    private void onSendFile() {
        Intent intent = new Intent(Intent.ACTION_GET_CONTENT);
        intent.setType("*/*");
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        startActivityForResult(Intent.createChooser(intent, "Select file to send"), PICK_FILE_REQUEST);
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == PICK_FILE_REQUEST && resultCode == RESULT_OK && data != null) {
            Uri uri = data.getData();
            if (uri != null) {
                doSendFile(uri);
            }
        }
    }

    private String getFileName(Uri uri) {
        String name = "unknown";
        Cursor cursor = getContentResolver().query(uri, null, null, null, null);
        if (cursor != null) {
            int idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME);
            if (idx >= 0 && cursor.moveToFirst()) {
                name = cursor.getString(idx);
            }
            cursor.close();
        }
        return name;
    }

    private void doSendFile(Uri uri) {
        setButtonsEnabled(false);
        String fileName = getFileName(uri);
        setStatus("Sending: " + fileName);
        appendLog("Preparing file: " + fileName);

        new Thread(() -> {
            try {
                // Copy content URI to a temp file so C code can fopen it
                File tempFile = new File(getCacheDir(), fileName);
                InputStream is = getContentResolver().openInputStream(uri);
                FileOutputStream fos = new FileOutputStream(tempFile);
                byte[] buf = new byte[4096];
                int len;
                while ((len = is.read(buf)) > 0) {
                    fos.write(buf, 0, len);
                }
                fos.close();
                is.close();

                appendLog("Connecting and sending...");
                String result = sendFile(tempFile.getAbsolutePath());
                appendLog(result);
                setStatus(result);

                tempFile.delete();
            } catch (Exception e) {
                appendLog("Error: " + e.getMessage());
                setStatus("Send failed");
            }
            setButtonsEnabled(true);
        }).start();
    }

    private void onReceiveFile() {
        setButtonsEnabled(false);
        setStatus("Waiting for file...");
        appendLog("Connecting to receive file...");

        new Thread(() -> {
            String saveDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS).getAbsolutePath();
            String result = receiveFile(saveDir);
            appendLog(result);
            setStatus(result);
            appendLog("Saved to: " + saveDir);
            
            // If successfully received, scan the file so it appears in the Gallery/Downloads app immediately
            if (result != null && result.startsWith("File received: ")) {
                String filename = result.substring("File received: ".length());
                File savedFile = new File(saveDir, filename);
                MediaScannerConnection.scanFile(MainActivity.this, 
                        new String[]{savedFile.getAbsolutePath()}, null, null);
            }
            
            setButtonsEnabled(true);
        }).start();
    }
}
