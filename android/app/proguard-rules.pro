# O SDL e o nucleo C chamam estas classes por JNI: nada de renomear/remover.
-keep class org.libsdl.app.** { *; }
-keep class space.nuvio.nativelegacy.** { *; }
# A IA na TV: o codigo nativo do ONNX Runtime acha estas classes pelo nome.
-keep class ai.onnxruntime.** { *; }
