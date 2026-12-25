/* Networks.java — Runs the small networks: faces, their points, and filling a hole.
 *
 * exports: run(), open()
 * used_by: MainActivity.java, ObjectFinder.java
 * related: web/faces.js and web/worker.js prepare what goes in, and read what comes out
 * rules:   Bytes go in, the answer is JSON: the name of every output with its numbers
 *          in Base64. It has to stay the same as net() in tests/server.py.
 *          The network that fills holes needs a lot of memory, it is only open while it
 *          works. Without it the answer is empty, and the engine fills the hole.
 * agent:   claude-opus-5-6 | anthropic | 2026-12-25 | Android faces | created
 */
package io.github.laur23212.gimpcraft;

import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.util.Base64;

import java.io.FileInputStream;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.channels.FileChannel;
import java.util.Collections;
import java.util.HashMap;
import java.util.Map;

import org.json.JSONException;
import org.json.JSONObject;

import ai.onnxruntime.OnnxTensor;
import ai.onnxruntime.OnnxValue;
import ai.onnxruntime.OrtEnvironment;
import ai.onnxruntime.OrtException;
import ai.onnxruntime.OrtSession;

final class Networks {
    private static final int FILL = 512;

    private final Context context;
    private final OrtEnvironment environment = OrtEnvironment.getEnvironment();
    private final Map<String, OrtSession> sessions = new HashMap<>();

    Networks(Context context) {
        this.context = context;
    }

    /** Opens a network of the app, without copying it out of the package. */
    static OrtSession open(Context context, String name) throws IOException, OrtException {
        try (AssetFileDescriptor file = context.getAssets().openFd("models/" + name + ".onnx");
             FileInputStream in = new FileInputStream(file.getFileDescriptor());
             OrtSession.SessionOptions options = new OrtSession.SessionOptions()) {
            ByteBuffer model = in.getChannel().map(FileChannel.MapMode.READ_ONLY, file.getStartOffset(), file.getLength());

            options.setIntraOpNumThreads(Math.max(2, Math.min(4, Runtime.getRuntime().availableProcessors() / 2)));
            return OrtEnvironment.getEnvironment().createSession(model, options);
        }
    }

    private static FloatBuffer floats(byte[] input, int from, int n, float scale) {
        FloatBuffer out = ByteBuffer.allocateDirect(4 * n).order(ByteOrder.nativeOrder()).asFloatBuffer();
        for (int i = 0; i < n; i++) out.put(i, (input[from + i] & 255) * scale);
        return out;
    }

    String run(String name, byte[] input) throws IOException, OrtException, JSONException {
        if (name.equals("fill")) return fill(input);

        int size = name.equals("face-detector") ? 640 : 192;
        OrtSession session = sessions.get(name);
        if (session == null) sessions.put(name, session = open(context, name));

        JSONObject answer = new JSONObject();
        FloatBuffer values = floats(input, 0, 3 * size * size, size == 640 ? 1f : 1f / 255f);
        try (OnnxTensor picture = OnnxTensor.createTensor(environment, values, new long[] {1, 3, size, size});
             OrtSession.Result out = session.run(Collections.singletonMap(session.getInputNames().iterator().next(), picture))) {
            for (Map.Entry<String, OnnxValue> e : out) {
                FloatBuffer from = ((OnnxTensor) e.getValue()).getFloatBuffer();
                ByteBuffer bytes = ByteBuffer.allocate(4 * from.remaining()).order(ByteOrder.LITTLE_ENDIAN);
                bytes.asFloatBuffer().put(from);
                answer.put(e.getKey(), Base64.encodeToString(bytes.array(), Base64.NO_WRAP));
            }
        }
        return answer.toString();
    }

    /** A picture of 512 x 512 pixels, and where the hole is. */
    private String fill(byte[] input) throws IOException, OrtException, JSONException {
        int n = FILL * FILL;
        FloatBuffer hole = ByteBuffer.allocateDirect(4 * n).order(ByteOrder.nativeOrder()).asFloatBuffer();
        for (int i = 0; i < n; i++) hole.put(i, (input[3 * n + i] & 255) > 127 ? 1f : 0f);

        Map<String, OnnxTensor> inputs = new HashMap<>();
        try (OrtSession session = open(context, "fill");
             OnnxTensor picture = OnnxTensor.createTensor(environment, floats(input, 0, 3 * n, 1f / 255f), new long[] {1, 3, FILL, FILL});
             OnnxTensor mask = OnnxTensor.createTensor(environment, hole, new long[] {1, 1, FILL, FILL})) {
            inputs.put("image", picture);
            inputs.put("mask", mask);
            try (OrtSession.Result out = session.run(inputs)) {
                FloatBuffer drawn = ((OnnxTensor) out.get(0)).getFloatBuffer();
                byte[] bytes = new byte[3 * n];
                for (int i = 0; i < bytes.length; i++) bytes[i] = (byte) Math.max(0, Math.min(255, Math.round(drawn.get(i))));
                return new JSONObject().put("picture", Base64.encodeToString(bytes, Base64.NO_WRAP)).toString();
            }
        } catch (FileNotFoundException e) {
            return "{}";
        }
    }
}
