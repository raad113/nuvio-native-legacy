// Testes das regras puras da IA na TV (sem Android): gradle test --offline
plugins { kotlin("jvm") version "2.0.21" }
repositories { mavenCentral() }
dependencies { testImplementation("junit:junit:4.13.2") }
sourceSets {
    main { kotlin.srcDir("../../android/app/src/main/java/space/nuvio/nativelegacy/ai/regras") }
}
