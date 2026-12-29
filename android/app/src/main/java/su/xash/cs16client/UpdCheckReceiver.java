package su.xash.cs16client;

import android.app.AlarmManager;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.media.AudioAttributes;
import android.media.RingtoneManager;
import android.os.Build;

import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/**
 * Har ~3 soatda saytdagi mobile.json ni tekshiradi: yangi versiya chiqqan bo'lsa -
 * ovozli bildirishnoma "Yangi versiya chiqdi" (bosilsa ilova ochilib, yangilash oynasi chiqadi).
 * Har bir yangi build uchun bir marta.
 */
public class UpdCheckReceiver extends BroadcastReceiver {
    static final String CH = "xc_newver";
    private static final String CONFIG_URL = "https://mmb.boost-top.com/mobile.json";

    static void schedule(Context ctx) {
        try {
            AlarmManager am = (AlarmManager) ctx.getSystemService(Context.ALARM_SERVICE);
            if (am == null) return;
            int fl = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? 0x04000000 /* FLAG_IMMUTABLE */ : 0);
            PendingIntent pi = PendingIntent.getBroadcast(ctx, 7, new Intent(ctx, UpdCheckReceiver.class), fl);
            long every = AlarmManager.INTERVAL_HOUR;   // "kutmoqda" eslatmasi 2 soatdan keyin chiqishi uchun - har soatda
            am.setInexactRepeating(AlarmManager.ELAPSED_REALTIME, android.os.SystemClock.elapsedRealtime() + every, every, pi);
        } catch (Exception ignored) {
        }
    }

    static int myBuild(Context ctx) {
        try {
            InputStream in = ctx.getAssets().open("bt_build.txt");
            byte[] b = new byte[32];
            int n = in.read(b);
            in.close();
            return Integer.parseInt(new String(b, 0, Math.max(0, n), "UTF-8").trim());
        } catch (Exception e) {
            return Integer.MAX_VALUE;
        }
    }

    @Override
    public void onReceive(final Context ctx, Intent intent) {
        final PendingResult pr = goAsync();
        new Thread(new Runnable() {
            @Override
            public void run() {
                try {
                    HttpURLConnection c = (HttpURLConnection) new URL(CONFIG_URL + "?t=" + System.currentTimeMillis()).openConnection();
                    c.setConnectTimeout(10000);
                    c.setReadTimeout(10000);
                    InputStream in = c.getInputStream();
                    ByteArrayOutputStream bo = new ByteArrayOutputStream();
                    byte[] buf = new byte[8192];
                    int k;
                    while ((k = in.read(buf)) > 0) bo.write(buf, 0, k);
                    in.close();
                    c.disconnect();
                    JSONObject cfg = new JSONObject(bo.toString("UTF-8"));
                    int b = cfg.optInt("apk_build", 0);
                    if (b > myBuild(ctx) && !BuildConfig.IS_GOOGLE_PLAY_BUILD) notifyNew(ctx, b);
                    try {
                        checkNews(ctx, cfg);
                    } catch (Exception ignored) {
                    }
                } catch (Exception ignored) {
                }
                try {
                    checkWait(ctx);
                } catch (Exception ignored) {
                }
                try {
                    checkBusy(ctx);
                } catch (Exception ignored) {
                } finally {
                    pr.finish();
                }
            }
        }).start();
    }

    static final String CH_SRV = "xc_srv";
    private static final String MAIN_SRV = "212.47.58.89:27015";

    /** Kechqurun (17:00-23:00) asosiy serverda 15+ o'yinchi bo'lsa - kuniga ko'pi bilan bitta xabar.
     *  Ilova oxirgi 6 soatda ochilgan bo'lsa yoki o'yinchi sozlamalarda o'chirgan bo'lsa - yuborilmaydi. */
    static void checkBusy(Context ctx) throws Exception {
        SharedPreferences p = ctx.getSharedPreferences("boosttop", Context.MODE_PRIVATE);
        if (!p.getBoolean("nsrv", true)) return;
        java.util.Calendar cal = java.util.Calendar.getInstance();
        int h = cal.get(java.util.Calendar.HOUR_OF_DAY);
        if (h < 17 || h >= 23) return;
        String day = cal.get(java.util.Calendar.YEAR) + "-" + cal.get(java.util.Calendar.DAY_OF_YEAR);
        if (day.equals(p.getString("srv_notified", ""))) return;
        if (System.currentTimeMillis() - p.getLong("last_open", 0) < 6 * 3600 * 1000L) return;
        HttpURLConnection c = (HttpURLConnection) new URL("https://mmb.boost-top.com/srvq.php?ip=" + MAIN_SRV).openConnection();
        c.setConnectTimeout(10000);
        c.setReadTimeout(10000);
        InputStream in = c.getInputStream();
        ByteArrayOutputStream bo = new ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        int k;
        while ((k = in.read(buf)) > 0) bo.write(buf, 0, k);
        in.close();
        c.disconnect();
        JSONObject j = new JSONObject(bo.toString("UTF-8"));
        int pl = j.optInt("pl", 0) - j.optInt("bots", 0);
        if (!j.optBoolean("ok") || pl < 15) return;
        String map = j.optString("map", "");
        String lang = p.getString("lang", "uz");
        String title = "ru".equals(lang) ? "На сервере " + pl + " игроков!" : "en".equals(lang) ? pl + " players on the server!" : "Serverda " + pl + " kishi o'ynayapti!";
        String text = ("ru".equals(lang) ? "Карта " + map + " - заходи!" : "en".equals(lang) ? "Map " + map + " - join now!" : "Xarita " + map + " - qo'shiling!");
        NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
        if (nm == null) return;
        Intent open = new Intent(ctx, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        int fl = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? 0x04000000 : 0);
        PendingIntent pi = PendingIntent.getActivity(ctx, 3, open, fl);
        Notification.Builder nb;
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel ch = new NotificationChannel(CH_SRV, "Server faolligi", NotificationManager.IMPORTANCE_DEFAULT);
            nm.createNotificationChannel(ch);
            nb = new Notification.Builder(ctx, CH_SRV);
        } else {
            nb = new Notification.Builder(ctx);
        }
        nb.setSmallIcon(ctx.getApplicationInfo().icon).setContentTitle(title).setContentText(text).setContentIntent(pi).setAutoCancel(true);
        nm.notify(1003, nb.build());
        p.edit().putString("srv_notified", day).apply();
    }

    static void notifyNew(Context ctx, int build) {
        SharedPreferences p = ctx.getSharedPreferences("boosttop", Context.MODE_PRIVATE);
        if (p.getInt("upd_notified", 0) >= build) return;
        try {
            String lang = p.getString("lang", "uz");
            String title = "ru".equals(lang) ? "Вышла новая версия X CLIENT!" : "en".equals(lang) ? "New X CLIENT version!" : "X CLIENT ning yangi versiyasi chiqdi!";
            String text = "ru".equals(lang) ? "Нажмите, чтобы обновить" : "en".equals(lang) ? "Tap to update" : "Yangilash uchun bosing";
            NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
            if (nm == null) return;
            Intent open = new Intent(ctx, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP).putExtra("upd", true);
            int fl = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? 0x04000000 : 0);
            PendingIntent pi = PendingIntent.getActivity(ctx, 2, open, fl);
            Notification.Builder nb;
            if (Build.VERSION.SDK_INT >= 26) {
                NotificationChannel ch = new NotificationChannel(CH, "Yangi versiya", NotificationManager.IMPORTANCE_HIGH);
                ch.setSound(RingtoneManager.getDefaultUri(RingtoneManager.TYPE_NOTIFICATION),
                        new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_NOTIFICATION).build());
                ch.enableVibration(true);
                nm.createNotificationChannel(ch);
                nb = new Notification.Builder(ctx, CH);
            } else {
                nb = new Notification.Builder(ctx).setDefaults(Notification.DEFAULT_ALL).setPriority(Notification.PRIORITY_HIGH);
            }
            nb.setSmallIcon(ctx.getApplicationInfo().icon)
                    .setContentTitle(title)
                    .setContentText(text)
                    .setContentIntent(pi)
                    .setAutoCancel(true);
            nm.notify(1002, nb.build());
            p.edit().putInt("upd_notified", build).apply();
        } catch (Exception ignored) {
        }
    }

    // ---------------- "X CLIENT sizni kutmoqda" va yangiliklar: ovozli (mayin musiqa + tanlangan tildagi ovoz) ----------------

    static String lang(SharedPreferences p) {
        String l = p.getString("lang", "uz");
        return "ru".equals(l) || "en".equals(l) ? l : "uz";
    }

    /** Ilova yoki o'yin hozir ekranda ochiqmi (o'ynayotgan odamga "kutmoqda" demaymiz). */
    static boolean appVisible(Context ctx) {
        try {
            android.app.ActivityManager am = (android.app.ActivityManager) ctx.getSystemService(Context.ACTIVITY_SERVICE);
            java.util.List<android.app.ActivityManager.RunningAppProcessInfo> l = am == null ? null : am.getRunningAppProcesses();
            if (l == null) return false;
            for (android.app.ActivityManager.RunningAppProcessInfo i : l)
                if (i.processName != null && i.processName.startsWith(ctx.getPackageName())
                        && i.importance <= android.app.ActivityManager.RunningAppProcessInfo.IMPORTANCE_VISIBLE)
                    return true;
        } catch (Exception ignored) {
        }
        return false;
    }

    /** 2 soatdan beri kirilmagan bo'lsa - ovozli eslatma. Bir marta, o'yinchi hali ham kirmasa keyingi kuni yana
     *  (ketma-ket ko'pi bilan 3 ta). Tunda (23:00-9:00) chiqmaydi. Sozlamalarda o'chirsa bo'ladi. */
    static void checkWait(Context ctx) {
        SharedPreferences p = ctx.getSharedPreferences("boosttop", Context.MODE_PRIVATE);
        if (!p.getBoolean("nwait", true)) return;
        long now = System.currentTimeMillis();
        if (appVisible(ctx)) {
            p.edit().putLong("last_open", now).putInt("wait_count", 0).apply();
            return;
        }
        long last = p.getLong("last_open", 0);
        if (last == 0 || now - last < 2 * 3600 * 1000L) return;
        int h = java.util.Calendar.getInstance().get(java.util.Calendar.HOUR_OF_DAY);
        if (h < 9 || h >= 23) return;
        int cnt = p.getInt("wait_count", 0);
        if (cnt >= 3) return;
        long lastN = p.getLong("wait_notified", 0);
        if (lastN > last && now - lastN < 22 * 3600 * 1000L) return;
        String l = lang(p);
        String title = "ru".equals(l) ? "X CLIENT ждёт тебя!" : "en".equals(l) ? "X CLIENT is waiting for you!" : "X CLIENT sizni kutmoqda!";
        String text = "ru".equals(l) ? "Заходи поиграть - друзья и сервера ждут" : "en".equals(l) ? "Come back and play" : "Keling, birga o'ynaymiz!";
        if (voiceNotify(ctx, "xc_wait_" + l, "ru".equals(l) ? "Напоминание" : "en".equals(l) ? "Reminder" : "Eslatma", title, text, 1004))
            p.edit().putLong("wait_notified", now).putInt("wait_count", cnt + 1).apply();
    }

    /** mobile.json dagi "news" ga yangi yozuv qo'shilsa - ovozli bildirishnoma (o'rnatilgandan keyingi birinchi tekshiruvda
     *  eski yangiliklar faqat eslab qolinadi, xabar yuborilmaydi). */
    static void checkNews(Context ctx, JSONObject cfg) {
        SharedPreferences p = ctx.getSharedPreferences("boosttop", Context.MODE_PRIVATE);
        Object nw = cfg.opt("news");
        org.json.JSONArray arr = nw instanceof org.json.JSONArray ? (org.json.JSONArray) nw
                : nw instanceof JSONObject ? new org.json.JSONArray().put(nw) : new org.json.JSONArray();
        String l = lang(p);
        String seen = p.getString("news_seen", null);
        StringBuilder all = new StringBuilder(",");
        String newMsg = null;
        for (int i = 0; i < arr.length(); i++) {
            JSONObject n = arr.optJSONObject(i);
            if (n == null) continue;
            if (BuildConfig.IS_GOOGLE_PLAY_BUILD && n.optString("url", "").toLowerCase(java.util.Locale.US).contains(".apk")) continue;
            String msg = n.optString(l, "");
            if (msg.length() == 0) msg = n.optString("ru", n.optString("uz", n.optString("text", "")));
            if (msg.length() == 0) continue;
            String id = n.optString("id", "");
            if (id.length() == 0) id = "h" + Integer.toHexString(msg.hashCode());
            id = id.replace(",", "_");
            all.append(id).append(',');
            if (seen != null && !seen.contains("," + id + ",") && newMsg == null) newMsg = msg;
        }
        p.edit().putString("news_seen", all.toString()).apply();
        if (newMsg == null || !p.getBoolean("nnews", true)) return;
        String title = "ru".equals(l) ? "Новости X CLIENT" : "en".equals(l) ? "X CLIENT news" : "X CLIENT yangiliklari";
        voiceNotify(ctx, "xc_news_" + l, "ru".equals(l) ? "Новости" : "en".equals(l) ? "News" : "Yangiliklar", title, newMsg, 1005);
    }

    static boolean voiceNotify(Context ctx, String sound, String chName, String title, String text, int id) {
        try {
            NotificationManager nm = (NotificationManager) ctx.getSystemService(Context.NOTIFICATION_SERVICE);
            if (nm == null) return false;
            int rid = ctx.getResources().getIdentifier(sound, "raw", ctx.getPackageName());
            android.net.Uri snd = rid != 0 ? android.net.Uri.parse("android.resource://" + ctx.getPackageName() + "/" + rid)
                    : RingtoneManager.getDefaultUri(RingtoneManager.TYPE_NOTIFICATION);
            Intent open = new Intent(ctx, MainActivity.class).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_CLEAR_TOP);
            int fl = PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? 0x04000000 : 0);
            PendingIntent pi = PendingIntent.getActivity(ctx, id, open, fl);
            Notification.Builder nb;
            if (Build.VERSION.SDK_INT >= 26) {
                // kanal ovozi keyin o'zgarmaydi - shuning uchun har til va tur uchun alohida kanal
                NotificationChannel ch = new NotificationChannel(sound, chName, NotificationManager.IMPORTANCE_HIGH);
                ch.setSound(snd, new AudioAttributes.Builder().setUsage(AudioAttributes.USAGE_NOTIFICATION)
                        .setContentType(AudioAttributes.CONTENT_TYPE_SPEECH).build());
                nm.createNotificationChannel(ch);
                nb = new Notification.Builder(ctx, sound);
            } else {
                nb = new Notification.Builder(ctx).setSound(snd).setPriority(Notification.PRIORITY_HIGH);
            }
            nb.setSmallIcon(ctx.getApplicationInfo().icon).setContentTitle(title).setContentText(text)
                    .setStyle(new Notification.BigTextStyle().bigText(text))
                    .setContentIntent(pi).setAutoCancel(true);
            nm.notify(id, nb.build());
            return true;
        } catch (Exception e) {
            return false;
        }
    }
}
