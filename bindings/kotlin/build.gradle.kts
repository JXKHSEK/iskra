plugins {
    kotlin("jvm") version "2.5.0"
    application
}

repositories {
    mavenCentral()
}

kotlin {
    jvmToolchain(17)
}

sourceSets {
    main {
        kotlin.srcDirs("src", "demo")
    }
}

val nativeDir = rootProject.projectDir.resolve("../../dist").normalize()

application {
    mainClass.set("DemoKt")
    applicationDefaultJvmArgs = listOf("-Djava.library.path=${nativeDir.absolutePath}")
}

tasks.register<JavaExec>("iskraTest") {
    group = "verification"
    description = "Run the Kotlin binding test suite."
    mainClass.set("IskraTestKt")
    classpath = sourceSets["main"].runtimeClasspath
    systemProperty("java.library.path", nativeDir.absolutePath)
}

// Build the native library and run everything with one command:
//   powershell -ExecutionPolicy Bypass -File tools\build_jvm.ps1
//   gradle -p bindings/kotlin iskraTest
