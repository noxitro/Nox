// Copyright (c) 2023-2026 noxitro
// SPDX-License-Identifier: MIT

namespace ReflectionGenerator;

public abstract class BaseCodeWriter
{
		/// <summary>
		/// ネストの深さ
		/// </summary>
		protected uint _NestDepth = 0;

		public readonly ref struct IndentScope : IDisposable
		{
			private readonly BaseCodeWriter _writer;
			private readonly ReadOnlySpan<char> _end;

			public IndentScope(BaseCodeWriter w)
			{
				_writer = w;
				_writer.Push();
				_end = ReadOnlySpan<char>.Empty;
			}

			public IndentScope(BaseCodeWriter w, ReadOnlySpan<char> begin, ReadOnlySpan<char> end)
			{
				_writer = w;
				_writer.WriteLine(begin);
				_writer.Push();
				_end = end;
			}

			void IDisposable.Dispose()
			{
				if (_end.IsEmpty == false)
				{
					_writer.WriteLine(_end);
				}
				_writer.Pop();
			}
		}

		public void Push()
		{
			++_NestDepth;
    }

		public void Pop()
		{
			--_NestDepth;
    }

    public IndentScope Indent() => new IndentScope(this);
		public IndentScope Indent(ReadOnlySpan<char> begin, ReadOnlySpan<char> end) => new IndentScope(this, begin, end);

		public abstract void Write(ReadOnlySpan<char> str);
    public abstract void Write<T>(string str, params T[] args) where T : struct;
    public abstract void WriteLine(ReadOnlySpan<char> str);
    public abstract void WriteLine<T>(string str, T args0, params T[] args) where T : struct;
    public abstract void WriteLine(string str, string args0, params string[] args);
		public void WriteNewLine(uint line = 1)
		{
			Span<char> newLine = stackalloc char[(int)line*2];
			for (int i = 0; i < line; i++)
			{
				newLine[i] = '\r'; //  改行文字を追加
				newLine[i+1] = '\n'; //  改行文字を追加
			}
			Write(newLine);
		}

		public void WriteNest()
		{
        if (_NestDepth == 0)
        {
            return; //  ネストがない場合は何もしない
        }
			Span<char> nestStr = stackalloc char[(int)_NestDepth];
			for (int i = 0; i < _NestDepth; i++)
			{
				nestStr[i] = '\t'; //  タブ文字を追加
			}
			Write(nestStr);
		}

    public void WriteLineIgnoreNest(ReadOnlySpan<char> str)
    {
        Write(str);
        WriteNewLine(1);
		}
	}

/// <summary>
/// コードジェネレータ
/// </summary>
public class CodeWriter : BaseCodeWriter, IDisposable
	{
    #region 型定義
    public enum ScopeType : byte
    {
        /// <summary>
        /// 宣言 {};
        /// </summary>
        Decl,

        /// <summary>
        /// 定義 {}
        /// </summary>
        Define,

        /// <summary>
        /// 宣言(丸括弧) ();
        /// </summary>
        Decl_Paren
    }
    #endregion

    #region 非公開フィールド
		private readonly StreamWriter _stream;

    /// <summary>
    /// 書き出し先のパス。閉じるまではメモリ (_stream の下の MemoryStream) に溜める
    /// </summary>
    private readonly string _filePath;

    private bool _isClosed = false;

    private Stack<ScopeType> _scopeStack = new Stack<ScopeType>();

#endregion

    #region 公開メソッド
    /// <summary>
    /// 閉じたときに path へ書き出します。中身が既存のファイルと同じなら書き込みません
    /// </summary>
    /// <param name="path"></param>
    public CodeWriter(string path)
    {
        //	BOM なしの UTF-8 で書く (Encoding.UTF8 は BOM を付ける)。AGENTS.md の「ファイル形式」
        _stream = new System.IO.StreamWriter(new System.IO.MemoryStream(), new System.Text.UTF8Encoding(false));
        _filePath = path;
    }

    public void Dispose()
    {
        //  ネストのエラーチェック
        if (_NestDepth > 0 || _scopeStack.Count > 0)
        {
#if DEBUG
            Trace.ErrorLine("ネストが正しく記述されていません thisName: ", _filePath);
#endif
        }

        Close();
    }

    /// <summary>
    /// 溜めた中身をファイルへ書き出します。
    /// 既存のファイルと中身が同じなら書き込まず、更新日時を変えない。生成物の更新日時が
    /// 毎回新しくなると、MSBuild は中身が同じでも生成物とそれを読む翻訳単位を再コンパイルする
    /// </summary>
    public void Close()
    {
        if (_isClosed)
        {
            return;
        }
        _isClosed = true;

        _stream.Flush();
        System.IO.MemoryStream memoryStream = (System.IO.MemoryStream)_stream.BaseStream;
        ReadOnlySpan<byte> content = memoryStream.GetBuffer().AsSpan(0, (int)memoryStream.Length);
        if (IsSameContent(_filePath, content) == false)
        {
            using System.IO.FileStream fileStream = new(_filePath, System.IO.FileMode.Create, System.IO.FileAccess.Write);
            fileStream.Write(content);
        }
        _stream.Close();
    }

    public void PushScope(ScopeType scopeType)
    {
        _scopeStack.Push(scopeType);

        switch (scopeType)
        {
            case ScopeType.Define:
            case ScopeType.Decl:
                WriteLine("{");
                break;

            case ScopeType.Decl_Paren:
                WriteLine("(");
                break;

            default:
                System.Diagnostics.Debug.Assert(false, $"未実装の項目:{scopeType.ToString()}");
                break;
        }

        Push();
    }

    public void PopScope()
    {
        Pop();  //  先にネストを抜けてから

        ScopeType scopeType = _scopeStack.Pop();

        switch (scopeType)
        {
            case ScopeType.Decl:
                WriteLine("};");
                break;

            case ScopeType.Define:
                WriteLine("}");
                break;

            case ScopeType.Decl_Paren:
                WriteLine(");");
                break;

            default:
                System.Diagnostics.Debug.Assert(false, $"未実装の項目:{scopeType.ToString()}");
                break;
        }

    }

    public override void Write(ReadOnlySpan<char> str)
    {
        _stream.Write(str);
    }

		public override void Write<T>(string str, params T[] args) where T : struct
		{
			_stream.WriteLine(str, args);
		}

		public override void WriteLine(ReadOnlySpan<char> str)
    {
        WriteNest();
			_stream.WriteLine(str);
		}

    public override void WriteLine<T>(string str, T args0, params T[] args) where T : struct
		{
			WriteNest();
			_stream.WriteLine(str, args0, args);
		}
		public override void WriteLine(string str, string args0, params string[] args)
		{
			WriteNest();
			_stream.WriteLine(str, args0, args);
		}

    #endregion

    #region 非公開メソッド
    private static bool IsSameContent(string path, ReadOnlySpan<byte> content)
    {
        System.IO.FileInfo fileInfo = new(path);
        if (fileInfo.Exists == false || fileInfo.Length != content.Length)
        {
            return false;
        }
        return System.IO.File.ReadAllBytes(path).AsSpan().SequenceEqual(content);
    }
    #endregion
	}

public class CodeStringBuilder : BaseCodeWriter
{
    #region フィールド
    private readonly System.Text.StringBuilder _stringBuilder = new ();
    #endregion

    #region 公開メソッド
    public void Clear()
    {
        _stringBuilder.Clear();
		}

    public override void Write(ReadOnlySpan<char> str)
    {
			_stringBuilder.Append(str);
		}

    public override void Write<T>(string str, params T[] args) where T : struct
    {
        _stringBuilder.AppendFormat(str, args);
		}

    public override void WriteLine(ReadOnlySpan<char> str)
    {
        WriteNest();
			_stringBuilder.Append(str);
        _stringBuilder.AppendLine();
    }
    public override void WriteLine<T>(string str, T args0, params T[] args) where T : struct
    {
        WriteNest();
			_stringBuilder.AppendFormat(str, args0, args);
        _stringBuilder.AppendLine();
    }

    public override void WriteLine(string str, string args0, params string[] args)
    {
        WriteNest();
        _stringBuilder.AppendFormat(str, args0, args);
        _stringBuilder.AppendLine();
    }

    public override string ToString()
    {
        return _stringBuilder.ToString();
		}
    #endregion
	}
