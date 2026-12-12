allprojects { repositories { google(); mavenCentral() } }
val sharedBuildDir = rootProject.layout.projectDirectory.dir("build")
rootProject.layout.buildDirectory.set(sharedBuildDir.dir("root"))
subprojects { layout.buildDirectory.set(sharedBuildDir.dir(name)) }
tasks.register("clean", Delete::class) { delete(rootProject.layout.buildDirectory) }
