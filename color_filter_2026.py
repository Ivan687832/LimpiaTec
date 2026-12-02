# Instalar librerias:
# pip install opencv-python flask paho-mqtt

import cv2
import json
import threading
import time
from datetime import datetime
from flask import Flask, Response
import paho.mqtt.client as mqtt

# Configuracion de red y camara
CAMERA_URL = "http://172.20.10.3:81/stream"
SERVER_PORT = 5000

# Configuracion MQTT (mismo broker que el ESP32 y Node-RED)
MQTT_BROKER = "broker.hivemq.com"
MQTT_PORT = 1883
MQTT_TOPIC_ALERTA = "robot/alerta"

# Area minima para considerar una hoja detectada
MIN_AREA = 500

app = Flask(__name__)
latest_frame = None
frame_lock = threading.Lock()

# Cliente MQTT
mqtt_client = mqtt.Client()
mqtt_client.connect(MQTT_BROKER, MQTT_PORT, 60)
mqtt_client.loop_start()


def callback(x):
    pass


# 1. Recibir, procesar video y enviar alerta por MQTT
def process_camera():
    global latest_frame
    objeto_detectado = False

    # Ventana de Trackbars para calibrar el color HSV
    cv2.namedWindow("Ajuste HSV")
    cv2.createTrackbar("H min", "Ajuste HSV", 0, 179, callback)
    cv2.createTrackbar("H max", "Ajuste HSV", 179, 179, callback)
    cv2.createTrackbar("S min", "Ajuste HSV", 50, 255, callback)
    cv2.createTrackbar("S max", "Ajuste HSV", 255, 255, callback)
    cv2.createTrackbar("V min", "Ajuste HSV", 50, 255, callback)
    cv2.createTrackbar("V max", "Ajuste HSV", 255, 255, callback)

    cap = cv2.VideoCapture(CAMERA_URL)

    while True:
        success, frame = cap.read()

        if not success:
            print("No se pudo recibir la imagen, reintentando...")
            cap.release()
            time.sleep(2)
            cap = cv2.VideoCapture(CAMERA_URL)
            continue

        height, width, _ = frame.shape

        # Filtro de color HSV
        hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

        h_min = cv2.getTrackbarPos("H min", "Ajuste HSV")
        h_max = cv2.getTrackbarPos("H max", "Ajuste HSV")
        s_min = cv2.getTrackbarPos("S min", "Ajuste HSV")
        s_max = cv2.getTrackbarPos("S max", "Ajuste HSV")
        v_min = cv2.getTrackbarPos("V min", "Ajuste HSV")
        v_max = cv2.getTrackbarPos("V max", "Ajuste HSV")

        lower = (h_min, s_min, v_min)
        upper = (h_max, s_max, v_max)
        mask = cv2.inRange(hsv, lower, upper)

        # Buscar contornos en la mascara
        contours, _ = cv2.findContours(
            mask,
            cv2.RETR_EXTERNAL,
            cv2.CHAIN_APPROX_SIMPLE
        )

        detectado_ahora = False

        if len(contours) > 0:
            largest_contour = max(contours, key=cv2.contourArea)
            area = cv2.contourArea(largest_contour)

            if area > MIN_AREA:
                detectado_ahora = True
                x, y, w, h = cv2.boundingRect(largest_contour)

                # Dibujar contorno, rectangulo y etiqueta
                cv2.drawContours(frame, [largest_contour], -1, (0, 255, 0), 2)
                cv2.rectangle(frame, (x, y), (x + w, y + h), (0, 0, 255), 2)
                cv2.putText(
                    frame,
                    "HOJA DETECTADA",
                    (x, y - 10),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.6,
                    (0, 0, 255),
                    2
                )

        # Publicar alerta por MQTT solo cuando cambie el estado
        if detectado_ahora != objeto_detectado:
            objeto_detectado = detectado_ahora
            payload = json.dumps({"alerta_hoja": objeto_detectado})
            mqtt_client.publish(MQTT_TOPIC_ALERTA, payload)
            print("Alerta enviada:", payload)

        # Mostrar mascara local
        cv2.imshow("Mascara HSV", mask)

        # Agregar texto y fecha al video
        timestamp = datetime.now().strftime("%d/%m/%Y %H:%M:%S")
        cv2.putText(
            frame,
            "Video procesado con Python",
            (20, 35),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.7,
            (0, 255, 0),
            2
        )
        cv2.putText(
            frame,
            timestamp,
            (20, height - 20),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.6,
            (255, 255, 0),
            2
        )

        # Codificar frame para Flask
        success, buffer = cv2.imencode(".jpg", frame)
        if success:
            with frame_lock:
                latest_frame = buffer.tobytes()

        cv2.waitKey(1)


# 2. Enviar video por HTTP (MJPEG)
def generate_video():
    while True:
        with frame_lock:
            frame = latest_frame

        if frame is not None:
            yield (
                b"--frame\r\n"
                b"Content-Type: image/jpeg\r\n\r\n"
                + frame
                + b"\r\n"
            )

        time.sleep(0.03)


@app.route("/")
def index():
    return """
    <html>
        <head>
            <title>Video Stream</title>
        </head>
        <body style="text-align:center; font-family:Arial">
            <h2>Video procesado con Python</h2>
            <img src="/video" width="50%">
        </body>
    </html>
    """


@app.route("/video")
def video():
    return Response(
        generate_video(),
        mimetype="multipart/x-mixed-replace; boundary=frame"
    )


if __name__ == "__main__":
    camera_thread = threading.Thread(target=process_camera, daemon=True)
    camera_thread.start()

    print("--------------------------------")
    print("SERVIDOR DE VIDEO INICIADO")
    print("Pagina: http://localhost:5000")
    print("Video:  http://localhost:5000/video")
    print("--------------------------------")

    app.run(
        host="0.0.0.0",
        port=SERVER_PORT,
        threaded=True,
        use_reloader=False
    )