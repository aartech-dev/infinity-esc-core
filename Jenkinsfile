// Jenkinsfile — Infinity ESC Core (clone-mode, minimal & hardened)
// Notes:
// - Dockerfile lives in docker/Dockerfile
// - Container clones sources itself (SOURCE_MODE=clone), so no /work/src mount
// - Only /output is mounted (rw) for artifacts
// - Security: read-only FS, tmpfs /tmp, drop all caps, no-new-privileges
// - Optional publish stages are guarded by env flags

pipeline {
	agent any

	triggers { cron('H 4 * * *') } // Daily run

	environment {
		TZ = 'UTC'

		// Image names/tags
		BUILDER_IMAGE = 'infinity-esc-core-builder:debian'
		DOCKERFILE    = 'docker/Dockerfile'

		// Git ref resolution (container will clone)
		REPO_URL     = 'https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git'
		GIT_REF_TYPE = 'branch'     // branch | tag | sha
		GIT_REF      = 'latest'     // 'latest' or concrete name (e.g. v1.1.0-dev)
		GIT_TAG_GLOB = 'v*'         // used when GIT_REF_TYPE=tag
		GIT_DEPTH    = '1'

		// Build matrix defaults
		BOARDS = 'auto'             // or CSV like boards/remora/v10,boards/remora/v12
		BUILD_MODES = 'standard,performance'
		BUILD_TYPE  = 'Release'
		CMAKE_GENERATOR = 'Ninja'
		CMAKE_BUILD_PROFILE_VAR = 'CORE_BUILD_PROFILE'

		// Output (host path)
		ARTIFACT_DIR = "${env.WORKSPACE}/artifacts"

		// Optional publishing
		PUBLISH_REPO = "${env.PUBLISH_REPO ?: 'slotracingclub/infinity'}"
		PUSH_DOCKER  = "${env.PUSH_DOCKER  ?: 'true'}"

		// Optional SFTP deploy
		DEPLOY_SFTP = "${env.DEPLOY_SFTP ?: 'false'}"
		SFTP_HOST   = "${env.SFTP_HOST   ?: ''}"
		SFTP_PATH   = "${env.SFTP_PATH   ?: '/uploads/infinity-esc-core'}"
	}

	options {
		timestamps()
		ansiColor('xterm')
		disableConcurrentBuilds()
	}

	stages {
		stage('Sanity: Docker & workspace') {
			steps {
				sh '''#!/bin/bash
					set -euo pipefail
					docker version >/dev/null
					rm -rf "$ARTIFACT_DIR"
					mkdir -p "$ARTIFACT_DIR"
					echo "[env] PUBLISH_REPO=$PUBLISH_REPO  PUSH_DOCKER=$PUSH_DOCKER  DEPLOY_SFTP=$DEPLOY_SFTP"
					echo "[env] REF=$GIT_REF_TYPE:$GIT_REF (glob=$GIT_TAG_GLOB depth=$GIT_DEPTH)"
				'''
			}
		}

		stage('Build builder image') {
			steps {
				sh '''#!/bin/bash
					set -euo pipefail
					export DOCKER_BUILDKIT=1
					docker build -t "$BUILDER_IMAGE" -f "$DOCKERFILE" .
				'''
			}
		}

		stage('Firmware matrix build (clone-mode)') {
			steps {
				sh '''#!/bin/bash
					set -euo pipefail
					export DOCKER_BUILDKIT=1

					docker run --rm \
						--network=bridge \
						--read-only \
						--tmpfs /tmp:rw,noexec,nosuid,size=64m \
						--cap-drop ALL \
						--security-opt no-new-privileges:true \
						--pids-limit 512 \
						--memory 2g --cpus 2.0 \
						-v "$ARTIFACT_DIR:/output" \
						-e SOURCE_MODE=clone \
						-e REPO_URL="$REPO_URL" \
						-e GIT_REF_TYPE="$GIT_REF_TYPE" \
						-e GIT_REF="$GIT_REF" \
						-e GIT_TAG_GLOB="$GIT_TAG_GLOB" \
						-e GIT_DEPTH="$GIT_DEPTH" \
						-e BOARDS="$BOARDS" \
						-e BUILD_MODES="$BUILD_MODES" \
						-e BUILD_TYPE="$BUILD_TYPE" \
						-e CMAKE_GENERATOR="$CMAKE_GENERATOR" \
						-e CMAKE_BUILD_PROFILE_VAR="$CMAKE_BUILD_PROFILE_VAR" \
						-e OUTPUT_DIR="/output" \
						"$BUILDER_IMAGE"
				'''
			}
		}

		stage('Archive artifacts') {
			steps {
				archiveArtifacts artifacts: 'artifacts/**', allowEmptyArchive: false, fingerprint: true
			}
		}

		stage('Publish builder image (optional)') {
			when { expression { return env.PUSH_DOCKER?.toBoolean() } }
			environment {
				DATE_TAG   = "builder-esc-${new Date().format('yyyyMMdd')}-${env.BUILD_NUMBER}"
				LATEST_TAG = "builder-esc-latest"
			}
			steps {
				sh '''#!/bin/bash
					set -euo pipefail
					echo "[publish] tagging -> $PUBLISH_REPO:$DATE_TAG and :$LATEST_TAG"
					docker tag "$BUILDER_IMAGE" "$PUBLISH_REPO:$DATE_TAG"
					docker tag "$BUILDER_IMAGE" "$PUBLISH_REPO:$LATEST_TAG"
					docker push "$PUBLISH_REPO:$DATE_TAG"
					docker push "$PUBLISH_REPO:$LATEST_TAG"
				'''
			}
		}

		stage('SFTP deploy artifacts (optional)') {
			when { expression { return env.DEPLOY_SFTP?.toBoolean() } }
			steps {
				withCredentials([usernamePassword(credentialsId: 'sftp_password', usernameVariable: 'SFTP_USER', passwordVariable: 'SFTP_PASS')]) {
					sh '''#!/bin/bash
						set -euo pipefail
						test -n "$SFTP_HOST" || { echo "[error] SFTP_HOST not set"; exit 64; }
						command -v lftp >/dev/null || { echo "[error] lftp not installed on agent"; exit 65; }
						lftp -u "$SFTP_USER","$SFTP_PASS" sftp://"$SFTP_HOST" -e "
							set sftp:connect-program 'ssh -o StrictHostKeyChecking=no';
							mkdir -p $SFTP_PATH;
							mirror -R $ARTIFACT_DIR $SFTP_PATH;
							bye
						"
					'''
				}
			}
		}
	}

	post {
		always {
			sh '''#!/bin/bash
				set -euo pipefail
				echo "[post] disk usage:"
				df -h || true
				echo "[post] docker images (top 20):"
				docker images --format '{{.Repository}}:{{.Tag}}  {{.Size}}' | head -n 20 || true
			'''
		}
		success { echo '[post] build SUCCESS' }
		failure { echo '[post] build FAILURE' }
	}
}
