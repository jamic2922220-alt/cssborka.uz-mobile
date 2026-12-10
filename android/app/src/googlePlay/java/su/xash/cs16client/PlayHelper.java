package su.xash.cs16client;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;

import com.google.android.play.core.appupdate.AppUpdateInfo;
import com.google.android.play.core.appupdate.AppUpdateManager;
import com.google.android.play.core.appupdate.AppUpdateManagerFactory;
import com.google.android.play.core.appupdate.AppUpdateOptions;
import com.google.android.play.core.install.model.AppUpdateType;
import com.google.android.play.core.install.model.UpdateAvailability;
import com.google.android.play.core.review.ReviewInfo;
import com.google.android.play.core.review.ReviewManager;
import com.google.android.play.core.review.ReviewManagerFactory;
import com.google.android.gms.tasks.OnCompleteListener;
import com.google.android.gms.tasks.OnSuccessListener;
import com.google.android.gms.tasks.Task;

/** Google Play versiyasi: rasmiy "baholang" oynasi va Play orqali yangilanish taklifi. */
final class PlayHelper {
    private PlayHelper() {
    }

    /** Google o'zi qachon ko'rsatishni hal qiladi (kvota bor) - chiqmasa ham xato emas. */
    static void askReview(final Activity a) {
        try {
            final ReviewManager m = ReviewManagerFactory.create(a);
            m.requestReviewFlow().addOnCompleteListener(new OnCompleteListener<ReviewInfo>() {
                @Override
                public void onComplete(Task<ReviewInfo> t) {
                    try {
                        if (t.isSuccessful() && !a.isFinishing()) m.launchReviewFlow(a, t.getResult());
                    } catch (Exception ignored) {
                    }
                }
            });
        } catch (Exception ignored) {
        }
    }

    /** Play'da yangi versiya bo'lsa - kuniga ko'pi bilan bir marta Google'ning yangilash oynasi (o'yinchi rad etishi mumkin). */
    static void checkUpdate(final Activity a) {
        try {
            final SharedPreferences p = a.getSharedPreferences("boosttop", Context.MODE_PRIVATE);
            long now = System.currentTimeMillis();
            if (now - p.getLong("play_upd_t", 0) < 20 * 3600 * 1000L) return;
            final AppUpdateManager m = AppUpdateManagerFactory.create(a);
            m.getAppUpdateInfo().addOnSuccessListener(new OnSuccessListener<AppUpdateInfo>() {
                @Override
                public void onSuccess(AppUpdateInfo info) {
                    try {
                        if (info.updateAvailability() == UpdateAvailability.UPDATE_AVAILABLE
                                && info.isUpdateTypeAllowed(AppUpdateType.IMMEDIATE) && !a.isFinishing()) {
                            p.edit().putLong("play_upd_t", System.currentTimeMillis()).apply();
                            m.startUpdateFlowForResult(info, a, AppUpdateOptions.defaultOptions(AppUpdateType.IMMEDIATE), 501);
                        }
                    } catch (Exception ignored) {
                    }
                }
            });
        } catch (Exception ignored) {
        }
    }
}
