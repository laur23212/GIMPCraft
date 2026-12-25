/* ObjectFinder.java — Finds what is at a point of the photo, with the network of the
 * Object Selection tool of the desktop (SAM 2.1 small), only on the phone.
 *
 * exports: look(), find()
 * used_by: MainActivity.java
 * rules:   The preparation and the answers have to stay the same as in tests/server.py.
 *          All calls come from one thread.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android app | created
 */
package io.github.laur23212.gimpcraft;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.util.Base64;

import java.io.FileInputStream;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.LongBuffer;
import java.nio.channels.FileChannel;
import java.util.Collections;
import java.util.HashMap;
import java.util.Map;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import ai.onnxruntime.OnnxTensor;
import ai.onnxruntime.OnnxValue;
import ai.onnxruntime.OrtEnvironment;
import ai.onnxruntime.OrtException;
import ai.onnxruntime.OrtSession;

final class ObjectFinder {
    private static final int SIZE = 1024;
    private static final int MASKS = 3 * 256 * 256;
    private static final float[] MEAN = {123.675f, 116.28f, 103.53f};
    private static final float[] DEVIATION = {58.395f, 57.12f, 57.375f};

    private final Context context;
    private final OrtEnvironment environment = OrtEnvironment.getEnvironment();
    private OrtSession decoder;
    private OrtSession.Result seen;

    ObjectFinder(Context context) {
        this.context = context;
    }

    private OrtSession open(String name) throws IOException, OrtException {
        try (AssetFileDescriptor file = context.getAssets().openFd("models/" + name);
             FileInputStream in = new FileInputStream(file.getFileDescriptor());
             OrtSession.SessionOptions options = new OrtSession.SessionOptions()) {
            ByteBuffer model = in.getChannel().map(FileChannel.MapMode.READ_ONLY, file.getStartOffset(), file.getLength());

            options.setIntraOpNumThreads(Math.max(2, Math.min(4, Runtime.getRuntime().availableProcessors() / 2)));
            return environment.createSession(model, options);
        }
    }

    /** Looks at a photo of 1024 x 1024 pixels. This is the slow part, a few seconds. */
    void look(byte[] jpeg) throws IOException, OrtException {
        Bitmap photo = BitmapFactory.decodeByteArray(jpeg, 0, jpeg.length);
        if (photo == null) throw new IOException("Not a picture");
        if (photo.getWidth() != SIZE || photo.getHeight() != SIZE) photo = Bitmap.createScaledBitmap(photo, SIZE, SIZE, true);

        int[] row = new int[SIZE];
        FloatBuffer values = ByteBuffer.allocateDirect(3 * SIZE * SIZE * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        for (int y = 0; y < SIZE; y++) {
            photo.getPixels(row, 0, SIZE, 0, y, SIZE, 1);
            for (int x = 0; x < SIZE; x++)
                for (int c = 0; c < 3; c++)
                    values.put(c * SIZE * SIZE + y * SIZE + x, (((row[x] >> (16 - 8 * c)) & 255) - MEAN[c]) / DEVIATION[c]);
        }
        photo.recycle();

        if (seen != null) {
            seen.close();
            seen = null;
        }
        /* the large network is only kept in memory while it is needed */
        try (OrtSession encoder = open("object-encoder.onnx");
             OnnxTensor input = OnnxTensor.createTensor(environment, values, new long[] {1, 3, SIZE, SIZE})) {
            seen = encoder.run(Collections.singletonMap("pixel_values", input));
        }
        if (decoder == null) decoder = open("object-decoder.onnx");
    }

    /** Points as [[x, y, kind], ...], from 0 to 1. Answers with three masks of 256 x 256. */
    String find(String json) throws JSONException, OrtException {
        if (seen == null || decoder == null) throw new IllegalStateException("No photo for the object finder");
        JSONArray points = new JSONArray(json);
        int n = points.length();
        float[] places = new float[2 * n];
        long[] kinds = new long[n];
        for (int i = 0; i < n; i++) {
            JSONArray p = points.getJSONArray(i);
            places[2 * i] = (float) p.getDouble(0) * SIZE;
            places[2 * i + 1] = (float) p.getDouble(1) * SIZE;
            kinds[i] = p.getLong(2);
        }

        Map<String, OnnxTensor> inputs = new HashMap<>();
        for (Map.Entry<String, OnnxValue> e : seen) inputs.put(e.getKey(), (OnnxTensor) e.getValue());
        try (OnnxTensor where = OnnxTensor.createTensor(environment, FloatBuffer.wrap(places), new long[] {1, 1, n, 2});
             OnnxTensor kind = OnnxTensor.createTensor(environment, LongBuffer.wrap(kinds), new long[] {1, 1, n});
             OnnxTensor boxes = OnnxTensor.createTensor(environment, FloatBuffer.allocate(0), new long[] {1, 0, 4})) {
            inputs.put("input_points", where);
            inputs.put("input_labels", kind);
            inputs.put("input_boxes", boxes);
            try (OrtSession.Result out = decoder.run(inputs)) {
                FloatBuffer sure = ((OnnxTensor) out.get("iou_scores").get()).getFloatBuffer();
                FloatBuffer masks = ((OnnxTensor) out.get("pred_masks").get()).getFloatBuffer();
                JSONArray scores = new JSONArray();
                byte[] bytes = new byte[MASKS];

                for (int i = 0; i < 3; i++) scores.put(sure.get(i));
                for (int i = 0; i < MASKS; i++) bytes[i] = (byte) Math.max(-127, Math.min(127, Math.round(masks.get(i) * 10)));
                return new JSONObject().put("scores", scores).put("masks", Base64.encodeToString(bytes, Base64.NO_WRAP)).toString();
            }
        }
    }
}
