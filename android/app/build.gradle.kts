import java.io.ByteArrayOutputStream

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

val repo = rootDir.parentFile

abstract class PackFaces : DefaultTask() {
    @get:InputFiles
    @get:PathSensitive(PathSensitivity.RELATIVE)
    abstract val sources: ConfigurableFileCollection

    @get:InputFile
    @get:PathSensitive(PathSensitivity.NONE)
    abstract val packer: RegularFileProperty

    @get:OutputDirectory
    abstract val out: DirectoryProperty

    @get:Inject
    abstract val exec: ExecOperations

    @TaskAction
    fun run() {
        val dir = out.get().asFile.resolve("packages")
        dir.deleteRecursively()
        dir.mkdirs()
        sources.files.filter { it.name == "manifest.json" }.map { it.parentFile }.sortedBy { it.name }.forEach { from ->
            exec.exec {
                commandLine("python3", packer.get().asFile.path, "pack", from.path, "-o", dir.resolve("${from.name}.owp").path)
                standardOutput = ByteArrayOutputStream()
            }
        }
    }
}

val packFaces = tasks.register<PackFaces>("packFaces") {
    sources.from(fileTree(repo.resolve("faces")), fileTree(repo.resolve("apps")), fileTree(repo.resolve("themes")) { exclude("theme-orbit/**") })
    packer.set(repo.resolve("tools/orbit.py"))
}

android {
    namespace = "com.orbitwatch.android"
    compileSdk = 36
    ndkVersion = "27.1.12297006"

    defaultConfig {
        applicationId = "com.orbitwatch.android"
        minSdk = 33
        targetSdk = 36
        versionCode = 1
        versionName = "0.1"
        ndk { abiFilters += listOf("arm64-v8a", "x86_64") }
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    androidResources {
        @Suppress("UnstableApiUsage")
        generateLocaleConfig = true
    }
}

androidComponents {
    onVariants { it.sources.assets?.addGeneratedSourceDirectory(packFaces, PackFaces::out) }
}

tasks.withType<Test>().configureEach {
    systemProperty("orbit.repo", repo.path)
}

dependencies {
    implementation(libs.androidx.core.ktx)
    implementation(libs.androidx.lifecycle.runtime.compose)
    implementation(libs.androidx.activity.compose)
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.ui)
    implementation(libs.androidx.material3)
    implementation(libs.kotlinx.coroutines.android)
    testImplementation(libs.junit)
}
